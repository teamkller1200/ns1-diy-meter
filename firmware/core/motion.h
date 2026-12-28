// 車輪のパルスかGPSから、速度と走った距離を出し、0-100km/hを自動で計る。画面のことは何も知らない。
#pragma once
#include "config.h"
namespace ns1 {
// 止まった所から発進すると自動で始まり、100km/hで終わる。押すボタンはない
class RunTimer {
 public:
  enum State : uint8_t { Rolling, Ready, Running };   // 走行中（一度止まるまで計らない） / 発進待ち / 計測中
  void reset() { *this = RunTimer(); }
  void still(uint64_t t);                              // 1秒以上止まっている間、呼び続ける
  void sample(uint64_t t, float kmh, uint64_t t_min, uint64_t t_moved);  // 速度1点。発進はt_minより後で、t_movedにはもう動いていた
  State state() const { return st_; }
  uint32_t elapsed_ms(uint64_t now) const { return st_ == Running && now > t0_ ? (uint32_t)((now - t0_) / 1000) : 0; }
  bool take(uint32_t* ms60, uint32_t* ms100);          // 100km/hに届いたら1回だけtrue
 private:
  State st_ = Rolling;
  bool done_ = false, have0_ = false;
  uint64_t t0_ = 0, t1_ = 0, lt_ = 0, tmin_ = 0, tmax_ = 0;
  float v1_ = 0, lv_ = 0, vmax_ = 0;
  uint32_t ms60_ = 0, ms100_ = 0;
};
class Motion {
 public:
  explicit Motion(const Config& c) : cfg_(c) { reset(); }
  void reset();
  void on_pulse(uint64_t t_us);             // 車輪の磁石1個ごと
  void on_gps(uint64_t t_us, float kmh);    // GPSの速度1回ごと。測位できていない時はNaN
  void tick(uint64_t now_us);               // 画面を描く直前に1回
  float speed() const { return v_; }        // km/h。速度の元がなければNaN
  uint32_t take_mm() { const uint32_t m = mm_; mm_ = 0; return m; }   // 前に聞いてから進んだ距離
  RunTimer& run() { return run_; }
  uint32_t rejected() const { return n_rej_; }
 private:
  static constexpr int kN = 37;             // 磁石は36個まで
  void push(uint64_t t);
  const Config& cfg_;
  uint64_t t_[kN], still_from_, first_, gps_t_, gps_rest_;
  int n_, bad_;
  float v_, gps_v_;
  double frac_;                             // mm未満の端数
  uint32_t mm_, n_rej_;
  RunTimer run_;
};
}  // namespace ns1
