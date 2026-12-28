#include "motion.h"
#include "mathx.h"
namespace ns1 {
// ---- 0-100 ----
void RunTimer::still(uint64_t) { if (st_ != Ready) { const bool d = done_; const uint32_t a = ms60_, b = ms100_; reset(); st_ = Ready; done_ = d; ms60_ = a; ms100_ = b; } have0_ = false; lv_ = 0; }
bool RunTimer::take(uint32_t* a, uint32_t* b) { if (!done_) return false; done_ = false; *a = ms60_; *b = ms100_; return true; }
void RunTimer::sample(uint64_t t, float v, uint64_t t_min, uint64_t t_moved) {
  if (st_ == Rolling) return;
  if (st_ == Ready) {
    // 発進の瞬間は、最初の2点（3km/h以上と、そこから3km/h以上速い点）を結んだ線が0になる時刻とみなす
    if (v < 3) return;
    if (!have0_) { have0_ = true; t1_ = lt_ = t; v1_ = lv_ = v; tmin_ = t_min; tmax_ = t_moved; return; }
    if (v < v1_ + 3) return;
    const float back = v1_ * (float)(t - t1_) / (v - v1_);
    const float most = t1_ > tmin_ ? (float)(t1_ - tmin_) : 0;
    t0_ = t1_ - (uint64_t)minf(back, most);
    if (t0_ > tmax_) t0_ = tmax_;
    st_ = Running; vmax_ = v; ms60_ = 0;
    lt_ = t1_; lv_ = v1_;
  }
  auto cross = [&](float k) { return (uint32_t)(((float)(lt_ - t0_) + (float)(t - lt_) * (k - lv_) / (v - lv_)) / 1000 + 0.5f); };
  if (!ms60_ && v >= 60 && lv_ < 60) ms60_ = cross(60);
  if (v >= 100 && lv_ < 100) { ms100_ = cross(100); done_ = true; st_ = Rolling; return; }
  vmax_ = maxf(vmax_, v);
  const uint64_t age = t - t0_;
  // 大きく減速した、のろのろ走っているだけ、長すぎる → 計測ではない
  if (v < vmax_ - 15 || (age > 5000000 && v < 15) || age > 90000000) { st_ = Rolling; return; }
  lt_ = t; lv_ = v;
}
// ---- 速度と距離 ----
void Motion::reset() {
  n_ = bad_ = 0; still_from_ = first_ = gps_t_ = gps_rest_ = 0;
  v_ = nanv(); gps_v_ = nanv(); frac_ = 0; mm_ = n_rej_ = 0;
  run_.reset();
}
void Motion::push(uint64_t t) {
  const int keep = cfg_.wheel_ppr + 1 < kN ? cfg_.wheel_ppr + 1 : kN;
  while (n_ >= keep) { for (int i = 1; i < n_; i++) t_[i - 1] = t_[i]; n_--; }
  t_[n_++] = t;
  frac_ += (double)cfg_.wheel_mm / cfg_.wheel_ppr;
  const uint32_t w = (uint32_t)frac_;
  mm_ += w; frac_ -= w;
}
void Motion::on_pulse(uint64_t t) {
  if (cfg_.wheel_ppr <= 0) return;
  const float d = (float)cfg_.wheel_mm / (float)cfg_.wheel_ppr;           // 1パルスのmm
  if (!n_) { push(t); first_ = t; return; }
  if (t <= t_[n_ - 1]) return;
  const float dt = (float)(t - t_[n_ - 1]);
  if (dt < d * 3600 / 200) { n_rej_++; return; }                          // 200km/hより速い間隔はノイズ
  int k = 1;
  if (n_ >= 3 && v_ > 20) {                                               // 走っている時に1パルスで半分・2倍になることはない
    const float r = dt / ((float)(t_[n_ - 1] - t_[n_ - 3]) / 2);
    // ただし捨てる回数が多すぎるなら、こちらの思い込みが違う（半分の速さで固まっている）ので数え直す
    if (r < 0.6f) { n_rej_++; bad_ += 2; if (bad_ < 6) return; n_ = 0; push(t); bad_ = 0; return; }
    if (r > 1.75f && r < 3.3f && absf(r - (float)roundi(r)) < 0.25f) k = roundi(r);   // 1〜2個の読み落としは埋める
  }
  if (bad_) bad_--;
  const uint64_t a = t_[n_ - 1];
  for (int i = 1; i <= k; i++) push(a + (t - a) * (uint64_t)i / (uint64_t)k);
  // 磁石の間隔のむらを消すため、そろい次第、丸1回転の時間で計る
  const float span = (float)(t_[n_ - 1] - t_[0]);
  v_ = d * (float)(n_ - 1) * 3600 / span;
  // 静止から等加速なら、発進は最初のパルスより「最初の間隔」の2.42倍以上は前にならない
  const uint64_t lead = (uint64_t)((float)(t_[1] - t_[0]) * 2.42f);
  run_.sample(t_[0] + (uint64_t)(span / 2), v_, t_[0] > lead ? t_[0] - lead : 0, first_);
  still_from_ = 0;
}
void Motion::on_gps(uint64_t t, float kmh) {
  if (cfg_.wheel_ppr > 0) return;                                         // 車輪のセンサーがあればそちらを使う
  if (is_nan(kmh) || kmh < 0 || kmh > 250) { gps_v_ = nanv(); return; }
  const bool rest = kmh < 1.5f;                                           // GPSは止まっていても少しふらつく
  if (!is_nan(gps_v_) && t > gps_t_ && t - gps_t_ < 3000000) {
    const float a = gps_v_ < 1.5f ? 0 : gps_v_, b = rest ? 0 : kmh;
    frac_ += (double)((a + b) / 2) * (double)(t - gps_t_) / 3600;   // km/h × us → mm
    const uint32_t w = (uint32_t)frac_; mm_ += w; frac_ -= w;
  }
  if (rest) { if (!still_from_) still_from_ = t; gps_rest_ = t; } else { if (still_from_) first_ = t; still_from_ = 0; run_.sample(t, kmh, gps_rest_, first_); }
  gps_v_ = kmh; gps_t_ = t; v_ = rest ? 0 : kmh;
}
void Motion::tick(uint64_t now) {
  if (cfg_.wheel_ppr > 0) {
    if (is_nan(v_)) v_ = 0;
    const float d = (float)cfg_.wheel_mm / (float)cfg_.wheel_ppr;
    if (n_ && now > t_[n_ - 1]) {
      const float since = (float)(now - t_[n_ - 1]);
      v_ = minf(v_, d * 3600 / since);                                    // 次のパルスが来ない分だけ下げていく
      if (since > clampf(d * 3600 / 1.0f, 1000e3f, 3000e3f)) { v_ = 0; n_ = 0; still_from_ = now; }   // 1km/h未満は停止
    }
    if (!n_) { v_ = 0; if (!still_from_) still_from_ = now; run_.still(now); }
    return;
  }
  if (!is_nan(gps_v_) && now > gps_t_ + 3000000) { gps_v_ = nanv(); still_from_ = 0; run_.reset(); }   // 3秒来なければ「--」
  if (is_nan(gps_v_)) v_ = nanv();
  else if (still_from_ && now > still_from_ + 1000000) run_.still(now);
}
}  // namespace ns1
