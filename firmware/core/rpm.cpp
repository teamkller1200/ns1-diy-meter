#include "rpm.h"
#include "mathx.h"
namespace ns1 {
void RpmEstimator::reset() {
  last_edge_ = last_acc_ = lost_lock_at_ = locked_at_ = last_tick_ = 0;
  nh_ = nr_ = 0;
  have_edge_ = locked_ = ever_ = false;
  rpm_ = target_ = 0;
  n_rej_ = n_miss_ = 0;
  sig_ = Signal::Waiting;
}
// 直近n個の採用済み間隔の中央値
float RpmEstimator::median(int n) const {
  float a[kN];
  if (n > nh_) n = nh_;
  for (int i = 0; i < n; i++) a[i] = hist_[nh_ - n + i];
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && a[j - 1] > a[j]; j--) { const float t = a[j]; a[j] = a[j - 1]; a[j - 1] = t; }
  return n ? a[n / 2] : 0;
}
// 直近n個の生の間隔が揃っているか
bool RpmEstimator::raw_consistent(int n, float tol, float* mean) const {
  if (nr_ < n) return false;
  float s = 0;
  for (int i = nr_ - n; i < nr_; i++) s += raw_[i];
  s /= (float)n;
  for (int i = nr_ - n; i < nr_; i++) if (absf(raw_[i] - s) > tol * s) return false;
  *mean = s;
  return true;
}
void RpmEstimator::accept(uint64_t t, float period) {
  if (nh_ == kN) { for (int i = 1; i < kN; i++) hist_[i - 1] = hist_[i]; nh_--; }
  hist_[nh_++] = period;
  last_acc_ = t;
  // 採用した間隔どうしがばらばらなら、信号ではなくノイズを拾っている
  if (nh_ == kN) {
    float lo = hist_[0], hi = hist_[0];
    for (float v : hist_) { lo = minf(lo, v); hi = maxf(hi, v); }
    if (hi > 1.9f * lo) { lose(t); return; }
  }
  target_ = to_rpm(median(3));
}
void RpmEstimator::lock(uint64_t t, float period) {
  nh_ = 0;
  for (int i = 0; i < 3; i++) hist_[nh_++] = period;
  last_acc_ = t;
  target_ = to_rpm(period);
  if (!locked_) locked_at_ = t;
  if (!locked_ && sig_ != Signal::Ok) rpm_ = target_;  // 復帰直後は0から這い上がらせない
  locked_ = true;
  ever_ = true;
  sig_ = Signal::Ok;
}
void RpmEstimator::unlock() { locked_ = false; nh_ = 0; nr_ = 0; }
// 間隔が崩れた。しばらく安定していた後なら少し待ち、合ったばかりならまぐれなのですぐ数字を消す
void RpmEstimator::lose(uint64_t t) {
  lost_lock_at_ = t;
  if (t - locked_at_ < 1000000) sig_ = Signal::Unstable;
  unlock();
}

void RpmEstimator::on_pulse(uint64_t t) {
  if (!have_edge_) { have_edge_ = true; last_edge_ = last_acc_ = t; return; }
  const float ri = (float)(t - last_edge_);
  // 1. 点火直後のリンギング: ありえない速さの間隔は見なかったことにする
  if (ri < 60e6f / (cfg_.rpm_plausible_max * cfg_.pulses_per_rev)) { n_rej_++; return; }
  last_edge_ = t;
  if (nr_ == kR) { for (int i = 1; i < kR; i++) raw_[i - 1] = raw_[i]; nr_--; }
  raw_[nr_++] = ri;
  float mean = 0;
  // 2. まだ信用していない間は、6回続けて揃うまで待つ
  if (!locked_) {
    if (raw_consistent(kR, 0.25f, &mean)) lock(t, mean);
    return;
  }
  const float p = median(kN), d = (float)(t - last_acc_), ratio = d / p;
  // 3. 今の思い込みと違う間隔で安定しているなら、思い込みの方を直す（2倍・半分で固まるのを防ぐ）
  if (raw_consistent(4, 0.12f, &mean) && absf(mean - p) > 0.25f * p) { lock(t, mean); return; }
  if (ratio < 0.7f) { n_rej_++; return; }            // 4. 途中に割り込んだノイズ
  if (ratio <= 1.45f) { accept(t, d); return; }      // 5. 普通の1回転
  const int k = roundi(ratio);                       // 6. 1〜2個の読み落とし
  if (k <= 3 && absf(ratio - (float)k) < 0.3f) { n_miss_ += (uint32_t)(k - 1); accept(t, d / (float)k); return; }
  lose(t);
}
void RpmEstimator::tick(uint64_t now) {
  const float dt = last_tick_ && now > last_tick_ ? (float)(now - last_tick_) : 0.0f;
  last_tick_ = now;
  if (locked_) {
    const float p = median(kN);
    const float since = now > last_acc_ ? (float)(now - last_acc_) : 0.0f;
    // 8回転分来なければ途切れたとみなす（高回転ほど早く気づく）
    if (since > clampf(8 * p, 60e3f, 400e3f)) {
      sig_ = to_rpm(p) > cfg_.lost_rpm ? Signal::Lost : Signal::Stopped;
      unlock();
      have_edge_ = false;
      return;
    }
    sig_ = Signal::Ok;
    rpm_ += (target_ - rpm_) * (dt / (dt + 25e3f));
  } else if (sig_ == Signal::Ok) {
    // 固定が外れても0.2秒だけは待つ。それでも揃わなければ数字を出さない
    if (now > lost_lock_at_ + 200000) sig_ = Signal::Unstable;
  } else if (sig_ == Signal::Unstable && now > last_edge_ + 400000) {
    sig_ = Signal::Lost;
    have_edge_ = false;
  } else if (sig_ != Signal::Unstable && have_edge_ && nr_ == kR && now < last_edge_ + 100000) {
    // 止まっているはずなのにパルスだけは来ている
    if (!lost_lock_at_ || now > lost_lock_at_ + 1000000) lost_lock_at_ = now;
    else if (now > lost_lock_at_ + 300000) sig_ = Signal::Unstable;
  }
}
}  // namespace ns1
