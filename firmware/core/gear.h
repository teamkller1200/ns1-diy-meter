// 回転数と速度の比から、何速に入っているかを見分ける。センサーは足さない
#pragma once
#include "config.h"
#include "mathx.h"
namespace ns1 {
class GearEst {
 public:
  void reset() { gear_ = cand_ = 0; cand_ms_ = lost_ms_ = 0; r_ = 0; trim_ = 1; }
  // rpmは読めない時に負。返すのは1〜6、わからない時（クラッチを切っている、遅すぎる）は0
  int update(uint32_t dt, float rpm, float kmh, const Config& c) {
    if (rpm < 1000 || is_nan(kmh) || kmh < 6) { r_ = 0; return miss(dt); }
    // 変速機だけの比。後輪の1回転の距離と、1次・2次の減速を割り戻す
    const float raw = rpm * (float)c.rear_mm * 60 / (kmh * 1e6f * c.primary * (float)c.teeth_rear / (float)c.teeth_front);
    const float d = (float)dt;
    if (r_ <= 0 || absf(raw / r_ - 1) > 0.15f) r_ = raw; else r_ += (raw - r_) * (d / (d + 100));
    if (absf(raw / r_ - 1) > 0.05f) return miss(dt);                 // 比が動いている間は決めない
    int g = 0; float best = 0.08f;                                    // どれからも8%以上離れていたらクラッチを切っている
    for (int i = 0; i < 6; i++) { const float e = absf(r_ / (c.gear[i] * trim_) - 1); if (e < best) { best = e; g = i + 1; } }
    if (!g) return miss(dt);
    if (g != cand_) { cand_ = g; cand_ms_ = 0; }
    cand_ms_ += dt; lost_ms_ = 0;
    if (cand_ms_ >= 200) gear_ = g;
    // 5速と6速の差は7%しかない。差の大きい1〜4速で、タイヤの減りや設定のずれを少しずつ合わせておく
    if (cand_ms_ >= 500 && g <= 4 && kmh > 20) trim_ = clampf(trim_ + (r_ / c.gear[g - 1] - trim_) * (d / 3000), 0.94f, 1.06f);
    return gear_;
  }
 private:
  int miss(uint32_t dt) { cand_ = 0; cand_ms_ = 0; lost_ms_ += dt; if (lost_ms_ > 700) gear_ = 0; return gear_; }   // 変速の一瞬では消さない
  int gear_ = 0, cand_ = 0;
  uint32_t cand_ms_ = 0, lost_ms_ = 0;
  float r_ = 0, trim_ = 1;
};
}  // namespace ns1
