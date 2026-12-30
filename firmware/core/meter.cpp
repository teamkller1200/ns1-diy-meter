#include "meter.h"
#include "mathx.h"
namespace ns1 {
// ランプを点ける異常。停止入力(100)は自分で止めただけなので外す。赤は、点火か充電が止まるもの
constexpr uint16_t kLampFaults = 0x6FF, kRedFaults = 0x080 | 0x400 | 0x001 | 0x010;
constexpr uint32_t kMagic = 0x314D534E;   // "NSM1"
constexpr uint64_t kOdoMax = 999999900000ull;   // 999,999.9 km
enum Err { kForm = 1, kRange = 3, kMoving = 5, kUnknown = 11 };   // 番号の意味はCDIと同じ
static int avg(uint64_t mm, uint32_t ms) { return ms > 5000 ? (int)((mm * 36 / ms + 5) / 10) : 0; }   // mm/ms×3.6
static uint16_t sum(const Saved& s) { return crc16((const uint8_t*)&s, (int)sizeof(Saved) - 2); }
void Meter::power_on(uint64_t now, const Saved* s) {
  cfg_ = Config();
  load_failed_ = false;
  if (s && s->magic == kMagic && (s->ver == 2 || s->ver == 3) && s->size == sizeof(Saved) && sum(*s) == s->crc) {
    s_ = *s;
    if (s_.trip_sel > 1) s_.trip_sel = 0;
    if (s_.ver == 2) { s_.ver = 3; reset_trip_b(); }              // トリップBがなかった頃の保存。オド、A、記録、設定はそのまま、Bは0から
  } else {
    load_failed_ = s != nullptr;
    s_ = Saved{};
    s_.magic = kMagic; s_.ver = 3; s_.size = sizeof(Saved);
    s_.shift_first = (uint16_t)cfg_.shift_first_rpm; s_.shift_flash = (uint16_t)cfg_.shift_flash_rpm;
    s_.water_hot = (uint16_t)cfg_.water_hot_c;
    s_.volt_low10 = (uint16_t)roundi(cfg_.volt_low * 10); s_.volt_high10 = (uint16_t)roundi(cfg_.volt_high * 10);
    s_.wheel_mm = (uint16_t)cfg_.wheel_mm; s_.wheel_ppr = (uint8_t)cfg_.wheel_ppr;
    s_.layout = (uint8_t)Layout::Ride; s_.dim = (uint8_t)Dim::Auto; s_.next_id = 1;
    s_.teeth_front = (uint8_t)cfg_.teeth_front; s_.teeth_rear = (uint8_t)cfg_.teeth_rear; s_.fuel_km = (uint16_t)cfg_.fuel_km;
  }
  apply();
  gauge_.power_on(now); motion_.reset(); gear_.reset(); btn_.reset(); last_ = now; still_at_ = 0; fresh_ = true;
  v_ = View{}; v_.speed = -1;
  now_ = now; clock_ = clock_at_ = status_at_ = cdi_at_ = run_at_ = save_at_ = 0; run_ms_ = 0;
  saved_mm_ = s_.dist_mm;
  dirty_ = run_best_ = was_moving_ = btn_moved_ = false;
  cdi_ = CdiInfo{}; cdi_shown_ = 0; fault_at_ = 0;
  th_ = tt_ = 0; i_ = j_ = LineIn();
}
void Meter::apply() {
  cfg_.shift_first_rpm = s_.shift_first; cfg_.shift_flash_rpm = s_.shift_flash;
  cfg_.shift_step_rpm = (cfg_.shift_flash_rpm - 200 - cfg_.shift_first_rpm) / (kLamps - 1);   // 点滅の200回転手前で20個目
  cfg_.water_hot_c = s_.water_hot;
  cfg_.volt_low = (float)s_.volt_low10 / 10; cfg_.volt_high = (float)s_.volt_high10 / 10;
  cfg_.wheel_mm = s_.wheel_mm; cfg_.wheel_ppr = s_.wheel_ppr;
  cfg_.teeth_front = s_.teeth_front; cfg_.teeth_rear = s_.teeth_rear; cfg_.fuel_km = s_.fuel_km;
}
int Meter::tx() { return tt_ == th_ ? -1 : (uint8_t)tx_[tt_++ % kTx]; }

void Meter::line(const LineIn& in_, bool commands) {
  const char* h = in_.str(0);
  int64_t a = 0, b = 0;
  if (h[0] == 'T' && !h[1]) {                                    // CDIの報告
    int64_t f[11] = {};
    for (int k = 2; k <= 10; k++) if (k == 6 ? !in_.hex(k, &f[k]) : !in_.num(k, &f[k])) return;
    cdi_at_ = now_ ? now_ : 1;
    cdi_.seen = cdi_.live = true;
    cdi_.sig = f[5] == 2 || f[5] == 3 ? Signal::Ok : f[5] == 4 ? Signal::Lost : Signal::Stopped;
    cdi_.rpm = (int)f[2]; cdi_.adv10 = (int)f[3]; cdi_.slot = (uint8_t)(f[4] & 3); cdi_.state = (uint8_t)f[5]; cdi_.fault = (uint16_t)f[6];
    cdi_.bat_mv = (int)f[7]; cdi_.cap_v = (int)f[8]; cdi_.miss = (uint32_t)f[9]; cdi_.noise = (uint32_t)f[10];
    if (cdi_.fault & kLampFaults & ~cdi_shown_) fault_at_ = cdi_at_;   // 新しい異常が増えた時に点滅させる
    cdi_shown_ = cdi_.fault;
    return;
  }
  if (!commands || h[0] != 'M' || !h[1] || h[2]) return;
  int64_t id = 0;
  if (!in_.num(1, &id)) return;
  int err = 0;
  const bool moving = this->moving();
  switch (h[1]) {
    case 'G': {                                                  // 今の設定
      o_.begin("MV"); o_.add(id); o_.add(1); o_.add(s_.layout); o_.add(s_.dim); o_.add(s_.shift_first); o_.add(s_.shift_flash);
      o_.add(s_.water_hot); o_.add(s_.volt_low10); o_.add(s_.volt_high10); o_.add(s_.wheel_mm); o_.add(s_.wheel_ppr);
      o_.add((int64_t)load_failed_); o_.add(s_.teeth_front); o_.add(s_.teeth_rear); o_.add(s_.fuel_km); send(); return;
    }
    case 'R': {                                                  // 0-100の記録1件。0番が一番新しい
      if (!in_.num(2, &a)) { err = kForm; break; }
      if (a < 0 || a >= s_.nrun) { err = kRange; break; }
      const Run& r = s_.run[a];
      o_.begin("MR"); o_.add(id); o_.add(a); o_.add(r.id); o_.add(r.min); o_.add(r.ms60); o_.add(r.ms100); send(); return;
    }
    case 'C':                                                    // 時計合わせ。日本時間での1970年からの秒
      if (!in_.num(2, &a)) err = kForm;
      else if (a < 1700000000 || a > 4102444800ll) err = kRange;
      else { clock_ = (uint64_t)a; clock_at_ = now_; }
      break;
    case 'S': {                                                  // 設定を1つ変える
      if (!in_.num(2, &a) || !in_.num(3, &b)) { err = kForm; break; }
      const bool look = a == 1 || a == 2 || a == 14;             // 表示の種類、明るさ、給油の残りだけは走行中も受け付ける
      if (moving && !look) { err = kMoving; break; }
      auto in = [&](int64_t lo, int64_t hi) { if (b < lo || b > hi) err = kRange; return !err; };
      switch (a) {
        case 1: if (in(0, 3)) s_.layout = (uint8_t)b; break;
        case 2: if (in(0, 2)) s_.dim = (uint8_t)b; break;
        case 3: if (in(1000, s_.shift_flash - 1200)) s_.shift_first = (uint16_t)b; break;
        case 4: if (in(s_.shift_first + 1200, 13000)) s_.shift_flash = (uint16_t)b; break;
        case 5: if (in(80, 118)) s_.water_hot = (uint16_t)b; break;
        case 6: if (in(90, 130)) s_.volt_low10 = (uint16_t)b; break;
        case 7: if (in(140, 159)) s_.volt_high10 = (uint16_t)b; break;
        case 8: if (in(1000, 2500)) s_.wheel_mm = (uint16_t)b; break;
        case 9: if (in(0, 36)) { s_.wheel_ppr = (uint8_t)b; motion_.reset(); } break;
        case 10: if (in(0, 9999999)) s_.odo_add_mm = b * 100000 - (int64_t)s_.dist_mm; break;   // オド。100m単位
        case 11: if (in(10, 20)) { s_.teeth_front = (uint8_t)b; gear_.reset(); } break;
        case 12: if (in(30, 55)) { s_.teeth_rear = (uint8_t)b; gear_.reset(); } break;
        case 13: if (in(30, 400)) s_.fuel_km = (uint16_t)b; break;
        case 14: if (in(0, s_.fuel_km)) s_.fuel_from_mm = s_.dist_mm - (uint64_t)(s_.fuel_km - b) * 1000000; break;   // 今の残り。負になっても引き算で元に戻る
        default: err = kUnknown;
      }
      if (!err) { apply(); dirty_ = true; }
      break;
    }
    case 'T':                                                    // トリップを0に。0か省略がA（給油までの距離も満タンに戻る）、1がB
      if (*in_.str(2) && !in_.num(2, &a)) err = kForm;
      else if (a < 0 || a > 1) err = kRange;
      else if (moving) err = kMoving;
      else { if (a) reset_trip_b(); else reset_trip_a(); dirty_ = true; }
      break;
    case 'F': if (moving) err = kMoving; else { reset_trip_a(); dirty_ = true; } break;   // 満タンにした。トリップAも0に戻る
    case 'P': gauge_.reset_peak(); break;
    case 'X':                                                    // 記録を消す。0なら全部
      if (!in_.num(2, &a)) err = kForm;
      else if (moving) err = kMoving;
      else if (!a) { s_.nrun = 0; dirty_ = true; }
      else {
        int k = 0;
        for (int i = 0; i < s_.nrun; i++) if (s_.run[i].id != a) s_.run[k++] = s_.run[i];
        s_.nrun = (uint8_t)k; dirty_ = true;                     // もう無い番号でもOKと返す（送り直しのため）
      }
      break;
    default: err = kUnknown;
  }
  if (err) { o_.begin("ME"); o_.add(id); o_.add(err); } else { o_.begin("MA"); o_.add(id); }
  send();
}
// 0.2秒ごとの報告。XIAOの走行ログにもなる。2番目が数字でないので、CDIの画面が自分への返事と取り違えることはない
void Meter::push_status() {
  o_.begin("MD"); o_.add("d");
  o_.add(is_nan(motion_.speed()) ? -1 : (int64_t)roundi(motion_.speed() * 10));   // 0.1km/h単位
  o_.add(v_.odo_100m); o_.add((uint32_t)(trip_a_mm() / 100000 % 100000)); o_.add(v_.peak_rpm);   // トリップは、本体にBを出していてもAの分
  o_.add((int64_t)motion_.run().state()); o_.add(motion_.run().elapsed_ms(now_));
  o_.add(s_.nrun); o_.add(s_.nrun ? s_.run[0].id : 0); o_.add(s_.layout); o_.add(s_.dim); o_.add(v_.clock_min);
  o_.add(avg(trip_a_mm(), s_.trip_ms)); o_.add(s_.trip_ms / 60000); o_.add(v_.range_km); o_.add(v_.gear);
  o_.add((uint32_t)(trip_b_mm() / 100000 % 100000)); o_.add(avg(trip_b_mm(), s_.trip_b_ms)); o_.add(s_.trip_b_ms / 60000);   // トリップB
  send();
}
// ハンドルのボタン。割り当ては config.h の btn_short、btn_double、btn_long
void Meter::button(Button::Event e) {
  const BtnAct a = e == Button::Short ? cfg_.btn_short : e == Button::Double ? cfg_.btn_double : e == Button::Long ? cfg_.btn_long : BtnAct::None;
  const bool hidden = v_.run_show && (Layout)s_.layout != Layout::Ride;   // 標準以外は、0-100の結果を出す10秒間、トリップが隠れる。見えない物は動かさない
  if (a == BtnAct::None || (a != BtnAct::View && hidden)) return;
  if (a == BtnAct::View) s_.layout = (uint8_t)((Layout)s_.layout == Layout::Ride ? Layout::Sport : Layout::Ride);   // ほかの表示の時は標準へ
  else if (a == BtnAct::TripSel) s_.trip_sel ^= 1;
  else if (btn_moved_ || moving()) return;                       // 0に戻すのは停止中だけ。押している間に少しでも走ったら戻さない
  else if (s_.trip_sel) reset_trip_b();
  else reset_trip_a();
  dirty_ = true;
}
const View& Meter::update(uint64_t now, Inputs in) {
  now_ = now;
  motion_.tick(now);
  s_.dist_mm += motion_.take_mm();
  const uint32_t dt = now > last_ ? (uint32_t)((now - last_) / 1000) : 0;
  last_ += (uint64_t)dt * 1000;
  if (motion_.speed() > 0 && dt < 1000) { s_.trip_ms += dt; s_.trip_b_ms += dt; }
  uint32_t a, b;
  if (motion_.run().take(&a, &b)) {
    run_best_ = true;
    for (int i = 0; i < s_.nrun; i++) if (s_.run[i].ms100 <= b) run_best_ = false;
    // いっぱいなら古いものから消す。ただし一番速い記録は残す
    int best = 0;
    for (int i = 1; i < s_.nrun; i++) if (s_.run[i].ms100 < s_.run[best].ms100) best = i;
    int drop = s_.nrun < kRuns ? s_.nrun : best == kRuns - 1 ? kRuns - 2 : kRuns - 1;
    for (int i = drop; i > 0; i--) s_.run[i] = s_.run[i - 1];
    if (s_.nrun < kRuns) s_.nrun++;
    s_.run[0] = Run{local_min(), a, b, s_.next_id, 0};
    s_.next_id = (uint16_t)(s_.next_id >= 60000 ? 1 : s_.next_id + 1);
    run_at_ = now; run_ms_ = b; dirty_ = true;
  }
  if (cdi_.live && now > cdi_at_ + 1000000) {                      // 1秒来なければ通信なし
    cdi_.live = false;
    if (cdi_.sig == Signal::Ok) cdi_.sig = (float)cdi_.rpm > cfg_.lost_rpm ? Signal::Lost : Signal::Stopped;   // 走行中に途切れた
  }
  const Button::Event e = btn_.update(now, in.button);
  if (btn_.down() && (moving() || motion_.speed() > 0)) btn_moved_ = true;
  if (e != Button::None) button(e);
  if (!btn_.down()) btn_moved_ = false;
  in.cdi = cdi_;
  in.layout = (Layout)s_.layout; in.dim = (Dim)s_.dim;
  in.speed_kmh = motion_.speed();
  if (clock_) in.clock_min = (int)(local_min() % 1440);
  v_ = gauge_.update(now, in);
  v_.odo_100m = (uint32_t)((odo_mm() > kOdoMax ? kOdoMax : odo_mm()) / 100000);
  v_.trip_b = s_.trip_sel;                                        // 本体に出す方。距離、平均速度、走行時間をまとめて替える
  const uint64_t trip = v_.trip_b ? trip_b_mm() : trip_a_mm();
  const uint32_t tms = v_.trip_b ? s_.trip_b_ms : s_.trip_ms;
  v_.trip_100m = (uint32_t)(trip / 100000 % 100000);              // 9999.9の次は0
  v_.avg_kmh = avg(trip, tms);
  v_.trip_min = (int)(tms / 60000);
  v_.range_km = (int)(left_mm() / 1000000);
  if (cfg_.wheel_ppr > 0 && v_.range_km <= cfg_.fuel_low_km) v_.fuel = true;
  v_.gear = gear_.update(dt, v_.rpm, motion_.speed(), cfg_);
  if (v_.neutral) v_.gear = 0;
  if (motion_.speed() == 0) { if (!still_at_) still_at_ = now ? now : 1; } else { still_at_ = 0; if (motion_.speed() > 0) fresh_ = false; }
  v_.stopped = still_at_ && (fresh_ || now > still_at_ + 1500000);
  if ((!v_.sweeping || v_.open.on) && cdi_.live) {
    const uint16_t f = cdi_.fault & kLampFaults;
    if (f) v_.ign = f & kRedFaults ? 2 : 1;
    v_.ign_off = !v_.sweeping && f && fault_at_ && now < fault_at_ + 8000000 && !v_.blink;   // 新しい異常は8秒点滅、そのあとは点きっぱなし
  }
  v_.run_show = run_at_ && now < run_at_ + 10000000;
  v_.run_ms100 = run_ms_; v_.run_best = run_best_;
  if (now >= status_at_ + 200000) { status_at_ = now; push_status(); }
  return v_;
}
// 走行中は100mごと、止まった時、スマホで何か変えた時
bool Meter::take_save(Saved* out) {
  const bool moving = motion_.speed() > 0;
  const bool stopped = was_moving_ && !moving && s_.dist_mm != saved_mm_;
  was_moving_ = moving;
  if (stopped) dirty_ = true;
  if (!dirty_ && s_.dist_mm - saved_mm_ < 100000) return false;
  if (save_at_ && now_ < save_at_ + 1000000) return false;       // 多くても1秒に1回
  s_.crc = sum(s_);
  *out = s_;
  dirty_ = false; saved_mm_ = s_.dist_mm; save_at_ = now_ ? now_ : 1;
  return true;
}
}  // namespace ns1
