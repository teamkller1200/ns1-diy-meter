#include "gauge.h"
#include "mathx.h"
namespace ns1 {
constexpr float kPark = -450.0f;  // 信号なしの針の位置（0の少し下）
void Gauge::power_on(uint64_t now) {
  t0_ = last_ = now;
  rpm_.reset();
  needle_ = kPark; vel_ = 0;
  peak_ = peak_cand_ = 0;
  peak_ms_ = run_ms_ = low_ms_ = high_ms_ = 0;
  hot_ = low_ = high_ = night_ = oil_ = red_ = org_ = flash_ = false; red_ms_ = org_ms_ = flash_ms_ = 0; oil_ms_ = hot_ms_ = bad_ms_ = 0;
  digits_ = -1;
  bl_ = -1;
  wf_ = vf_ = sf_ = df_ = nanv();
  speed_ = -1; speed_ms_ = 0;
  open_ = true; flash_all_ = false;
  v_ = View();
}
void Gauge::timed(bool cond, uint32_t delay, uint32_t dt, uint32_t* acc, bool* on, bool clear) {
  if (cond) { *acc += dt; if (*acc >= delay) *on = true; } else *acc = 0;
  if (*on && clear) *on = false;
}
// センサーの値をならす。範囲外やNaNは「壊れている」として、そのままNaNを返す
static float ramp(uint32_t t, float from, float len) { const float x = clampf(((float)t - from) / len, 0, 1); return x * x * (3 - 2 * x); }   // 0→1。両端はゆっくり
static float kick(uint32_t t, float from, float len) { return sinx(clampf(((float)t - from) / len, 0, 1) * kPi / 2); }   // 0→1。出だしに勢いがあり、終わりはゆっくり
// 文字盤の上の位置（0〜1）→ 回転数。目盛りの幅が場所で違うので、針の見た目の速さで動きを決めるために使う。scene.cppのrpm_degの逆
static float dial_rpm(float f, float max) {
  const float y = (f * 270 - 30) / 240;
  if (y < 0) return f * 9 * 4000;
  float u = y; for (int i = 0; i < 4; i++) u -= ((5 * u + u * u) / 6 - y) / ((5 + 2 * u) / 6);
  return 4000 + u * (max - 4000);
}
static float filt(float prev, float in, float lo, float hi, float dt_ms, float tau) {
  if (is_nan(in) || in < lo || in > hi) return nanv();
  return is_nan(prev) ? in : prev + (in - prev) * (dt_ms / (dt_ms + tau));
}
const View& Gauge::update(uint64_t now, const Inputs& in) {
  uint32_t dt = (uint32_t)((now - last_) / 1000);
  last_ += (uint64_t)dt * 1000;
  if (dt > 100) dt = 100;                         // 止まっていた間の分で針を飛ばさない
  rpm_.tick(now);
  // 回転数はCDIの報告を優先し、なければ純正タコの信号から数える
  const bool cdi = in.cdi.seen && (in.cdi.sig == Signal::Ok || !rpm_.valid());
  const Signal sig = cdi ? in.cdi.sig : rpm_.signal();
  const bool ok = sig == Signal::Ok;
  const float rpm = !ok ? 0 : cdi ? (float)in.cdi.rpm : rpm_.rpm();
  const uint32_t age = (uint32_t)((now - t0_) / 1000);
  v_.layout = in.layout;
  v_.cdi = in.cdi;
  v_.scale_max = cfg_.rpm_scale_max;
  v_.redline = cfg_.redline_rpm;
  v_.signal = sig;
  // 電源を入れた時の動き。エンジンがかかるか車輪が回ったら、その場で普段の画面へ（走行中の瞬断で再起動した時も出さない）
  const bool ride = in.layout == Layout::Ride;
  if (age >= (ride ? cfg_.open_ms : cfg_.sweep_ms) || ok || in.speed_kmh > 0.5f) open_ = false;
  v_.sweeping = open_;
  v_.open = Opening();
  v_.open.on = open_ && ride;
  if (v_.open.on) {            // 針が振れながら文字盤が点く → 針が戻る間にシフト表示が流れる → 右側が出る
    Opening& o = v_.open;
    o.needle = ramp(age, 0, 80); o.band = ramp(age, 310, 80); o.dim = ramp(age, 320, 70);
    o.speed = ramp(age, 900, 250); o.side = ramp(age, 1000, 250); o.dist = ramp(age, 1100, 250);
  }

  // 針: 行き過ぎない程度に減衰させたバネ。4msずつ刻んで、描画の速さで動きが変わらないようにする
  float target = ok ? clampf(rpm, 0, cfg_.rpm_scale_max + 300) : kPark;
  if (v_.sweeping) {
    const float x = (float)age / (float)cfg_.sweep_ms;      // 0→1で往復
    target = cfg_.rpm_scale_max * 0.5f * (1 - cosx(2 * kPi * x));
    if (ride) target = age < 1040 ? dial_rpm(kick(age, 40, 280) - (kick(age, 390, 650) + ramp(age, 390, 650)) / 2, cfg_.rpm_scale_max) : kPark;   // 振り上げ0.28秒、戻り0.65秒
  }
  const float w = v_.sweeping ? 60.0f : 38.0f;              // 1/秒。大きいほど素早い
  for (uint32_t left = dt; left;) {
    const uint32_t s = left > 4 ? 4 : left;
    const float h = (float)s * 0.001f;
    vel_ += (w * w * (target - needle_) - 1.8f * w * vel_) * h;
    needle_ += vel_ * h;
    left -= s;
  }
  needle_ = clampf(needle_, kPark, cfg_.rpm_scale_max + 400);
  v_.needle_rpm = needle_;

  // 数字: 1単位で毎コマ動く。大きく動いている時は素早く、ほぼ一定の時はゆっくり追って、下の桁のちらつきを抑える
  if (!ok) { digits_ = -1; df_ = nanv(); }
  else {
    const float e = is_nan(df_) ? 0 : absf(rpm - df_);
    const float tau = 600 - 560 * clampf((e - 60) / 240, 0, 1);      // ms。ずれ60以下で600、300以上で40
    df_ = is_nan(df_) ? rpm : df_ + (rpm - df_) * ((float)dt / ((float)dt + tau));
    if (digits_ < 0 || absf(df_ - (float)digits_) > 0.8f) digits_ = roundi(df_);
  }
  v_.rpm_digits = digits_;

  // 最高回転: 一瞬の読み違いを記録しないよう、続いた分だけ
  if (ok && rpm > peak_) {
    peak_cand_ = peak_ms_ ? minf(peak_cand_, rpm) : rpm;
    peak_ms_ += dt ? dt : 1;
    if (peak_ms_ >= cfg_.peak_confirm_ms) { peak_ = maxf(peak_, peak_cand_); peak_ms_ = 0; }
  } else peak_ms_ = 0;
  v_.peak_rpm = roundi(peak_ / 100) * 100;

  // シフトランプ
  const float lr = v_.sweeping ? needle_ : (ok ? rpm : 0);
  int n = 0;
  while (n < kLamps && lr >= cfg_.shift_first_rpm + (float)n * cfg_.shift_step_rpm) n++;
  const bool flash = !v_.sweeping && ok && rpm >= cfg_.shift_flash_rpm;
  if (v_.open.on) { n = roundi(kLamps * clampf(((float)age - 350) / 300, 0, 1)); v_.open.lamp_from = roundi(kLamps * clampf(((float)age - 750) / 350, 0, 1)); if (v_.open.lamp_from == kLamps) n = v_.open.lamp_from = 0; }   // 端から端まで点いて、端から消える
  v_.lamps = flash ? kLamps : n;
  v_.lamp_yellow = cfg_.shift_yellow;
  v_.lamp_red = cfg_.shift_red;

  // スポーツの画面の色: 入る時はすぐ、戻る時は少し下がった状態が続いてから
  const float rr = ok && !v_.sweeping ? rpm : 0;
  const bool was = red_;
  auto zone = [&](float in_at, bool* on, uint32_t* ms) {
    if (rr >= in_at) { *on = true; *ms = 0; }
    else if (rr >= in_at - cfg_.zone_back) *ms = 0;
    else if (*on && (*ms += dt) >= cfg_.zone_hold_ms) *on = false;
  };
  zone(cfg_.orange_rpm, &org_, &org_ms_);
  zone(cfg_.redline_rpm, &red_, &red_ms_);
  // 点滅は画面のコマに合わせて数える（半コマ手前で切り上げ）。点いている側から始める。
  // 標準ではレブメーターの点滅が先に始まるので、レッドに入ってもそのままの調子でつなげる
  const bool any = flash || red_;
  if ((any && !flash_all_) || (red_ && !was && !ride)) { flash_ = true; flash_ms_ = 0; }
  else if ((flash_ms_ += dt) + 8 >= cfg_.red_flash_ms) { flash_ = !flash_; flash_ms_ = 0; }
  v_.zone = red_ ? 2 : org_ ? 1 : 0;
  v_.zone_on = flash_;
  v_.lamps_flash_off = flash && !flash_;
  flash_all_ = any;

  // 水温と電圧
  wf_ = filt(wf_, in.water_c, -30, 160, (float)dt, 400);
  vf_ = filt(vf_, in.volt, 3, 20, (float)dt, 250);
  v_.water_ok = !is_nan(wf_);
  v_.volt_ok = !is_nan(vf_);
  if (!v_.water_ok) hot_ = false;
  else if (wf_ >= cfg_.water_hot_c) hot_ = true;
  else if (wf_ < cfg_.water_hot_c - cfg_.water_hyst_c) hot_ = false;
  timed(v_.volt_ok && vf_ < cfg_.volt_low, cfg_.volt_warn_delay_ms, dt, &low_ms_, &low_, !v_.volt_ok || vf_ > cfg_.volt_low + cfg_.volt_hyst);
  timed(v_.volt_ok && vf_ > cfg_.volt_high, cfg_.volt_warn_delay_ms, dt, &high_ms_, &high_, !v_.volt_ok || vf_ < cfg_.volt_high - cfg_.volt_hyst);
  v_.water_hot = hot_;
  v_.volt_bad = low_ || high_;
  v_.water_c = v_.water_ok ? roundi(wf_) : 0;
  v_.volt_x10 = v_.volt_ok ? roundi(vf_ * 10) : 0;
  const float ws = cfg_.water_max_c - cfg_.water_min_c, vs = cfg_.volt_max - cfg_.volt_min;
  v_.water_bar = v_.water_ok ? clampf((wf_ - cfg_.water_min_c) / ws, 0, 1) : 0;
  v_.volt_bar = v_.volt_ok ? clampf((vf_ - cfg_.volt_min) / vs, 0, 1) : 0;
  v_.water_red = (cfg_.water_hot_c - cfg_.water_min_c) / ws;
  v_.volt_red = (cfg_.volt_high - cfg_.volt_min) / vs;

  // 速度: 1秒に5回まで。境目でちらつかないように0.6km/h以上動いた時だけ変える
  sf_ = filt(sf_, in.speed_kmh, 0, 250, (float)dt, 120);
  speed_ms_ += dt;
  if (is_nan(sf_)) speed_ = -1;
  else if (speed_ < 0 || (speed_ms_ >= 200 && absf(sf_ - (float)speed_) > 0.6f)) { speed_ = roundi(sf_); speed_ms_ = 0; }
  v_.speed = speed_;

  v_.blink = (age / 350) % 2 == 0;
  // 点火系のランプ: 電源を入れた時に玉切れの確認で点き、回転信号が切れたら黄色。CDIの異常はMeterが重ねる
  const bool all = v_.sweeping && (!ride || (age >= 340 && age < 1160));   // 電源を入れた時は全部点けて、玉切れの確認にする
  v_.ign = all || v_.signal == Signal::Lost || v_.signal == Signal::Unstable ? 1 : 0;
  v_.ign_off = false;
  // 車体のランプ。オイルは揺れで一瞬入る分を無視するため、2秒続いたら点け、4秒なければ消す
  if (in.oil_low == oil_) oil_ms_ = 0; else if ((oil_ms_ += dt) >= (oil_ ? 4000u : 2000u)) { oil_ = in.oil_low; oil_ms_ = 0; }
  const bool wait = v_.open.on && age < 340;               // 黒い画面から始めるため、異常でないランプは全点灯の時まで待つ
  v_.turn_l = all || (in.turn_l && !wait); v_.turn_r = all || (in.turn_r && !wait); v_.beam = all || (in.beam && !wait); v_.neutral = all || (in.neutral && !wait);
  v_.oil = all || oil_; v_.fuel = all;
  hot_ms_ = hot_ ? hot_ms_ + (hot_ms_ < 60000 ? dt : 0) : 0;
  bad_ms_ = v_.volt_bad ? bad_ms_ + (bad_ms_ < 60000 ? dt : 0) : 0;
  v_.water_lamp = all || (hot_ && (hot_ms_ > 8000 || v_.blink));
  v_.volt_lamp = all || (v_.volt_bad && (bad_ms_ > 8000 || v_.blink));
  v_.rpm = ok ? rpm : -1;

  // 時計など
  if (ok) run_ms_ += dt;
  v_.run_min = (int)(run_ms_ / 60000);
  v_.clock_min = in.clock_min >= 0 && in.clock_min < 1440 ? in.clock_min : -1;
  v_.air_ok = !is_nan(in.air_c) && in.air_c > -40 && in.air_c < 60;
  v_.air_c = v_.air_ok ? roundi(in.air_c) : 0;

  // 明るさ
  if (in.dim == Dim::Day) night_ = false;
  else if (in.dim == Dim::Night) night_ = true;
  else if (!is_nan(in.ambient)) {
    if (in.ambient < cfg_.night_below) night_ = true;
    else if (in.ambient > cfg_.day_above) night_ = false;
  }
  const float want = (float)(night_ ? cfg_.backlight_night : cfg_.backlight_day);
  if (bl_ < 0) bl_ = want;
  const float step = (float)(cfg_.backlight_day - cfg_.backlight_night) * (float)dt / (float)cfg_.dim_fade_ms;
  bl_ = bl_ < want ? minf(want, bl_ + step) : maxf(want, bl_ - step);
  v_.backlight = roundi(bl_);
  return v_;
}
}  // namespace ns1
