// 点火パルスの時刻から回転数を出す。描画のことは何も知らない。
#pragma once
#include "config.h"
namespace ns1 {
enum class Signal : uint8_t {
  Waiting,   // まだ一度も回っていない
  Ok,        // 信用できる
  Stopped,   // 低い回転から止まった（普通のエンジン停止）
  Lost,      // 高い回転で急に途切れた（断線・キルスイッチなど）
  Unstable,  // パルスは来るが間隔がばらばらで信用できない
};
class RpmEstimator {
 public:
  explicit RpmEstimator(const Config& c) : cfg_(c) { reset(); }
  void reset();
  void on_pulse(uint64_t t_us);  // パルス1個ごと
  void tick(uint64_t now_us);    // 画面を描く直前に1回
  Signal signal() const { return sig_; }
  bool valid() const { return sig_ == Signal::Ok; }
  float rpm() const { return valid() ? rpm_ : 0.0f; }  // validでない時は使わないこと
  uint32_t rejected() const { return n_rej_; }
  uint32_t missed() const { return n_miss_; }
 private:
  static constexpr int kN = 5;   // 採用した間隔の履歴
  static constexpr int kR = 6;   // 生の間隔の履歴
  float to_rpm(float period_us) const { return 60e6f / (period_us * cfg_.pulses_per_rev); }
  float median(int n) const;
  void accept(uint64_t t, float period);
  void lock(uint64_t t, float period);
  void unlock();
  void lose(uint64_t t);
  bool raw_consistent(int n, float tol, float* mean) const;
  const Config& cfg_;
  uint64_t last_edge_, last_acc_, lost_lock_at_, locked_at_;
  float hist_[kN], raw_[kR];
  int nh_, nr_;
  bool have_edge_, locked_, ever_;
  float rpm_, target_;
  uint64_t last_tick_;
  uint32_t n_rej_, n_miss_;
  Signal sig_;
};
// 割り込み（書く側）と画面ループ（読む側）の受け渡し。書く側・読む側は1つずつ。
class PulseQueue {
 public:
  __attribute__((always_inline)) inline bool push(uint64_t t) {   // 割り込みの中（IRAM）で使うので必ず埋め込む
    const uint32_t h = head_;
    if (h - __atomic_load_n(&tail_, __ATOMIC_ACQUIRE) >= kCap) { overflow_ = overflow_ + 1; return false; }
    buf_[h % kCap] = t;
    __atomic_store_n(&head_, h + 1, __ATOMIC_RELEASE);
    return true;
  }
  bool pop(uint64_t* t) {
    const uint32_t tl = tail_;
    if (tl == __atomic_load_n(&head_, __ATOMIC_ACQUIRE)) return false;
    *t = buf_[tl % kCap];
    __atomic_store_n(&tail_, tl + 1, __ATOMIC_RELEASE);
    return true;
  }
  uint32_t overflow() const { return overflow_; }
 private:
  static constexpr uint32_t kCap = 128;
  uint64_t buf_[kCap] = {};
  uint32_t head_ = 0, tail_ = 0;
  volatile uint32_t overflow_ = 0;
};
}  // namespace ns1
