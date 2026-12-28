// 標準ライブラリに頼らない最小の数学関数。PC・ブラウザ・ESP32-S3で同じ計算になるように自前で持つ。
#pragma once
#include <stdint.h>
namespace ns1 {
constexpr float kPi = 3.14159265358979f;
inline bool is_nan(float v) { return v != v; }
inline float nanv() { return __builtin_nanf(""); }
inline float absf(float v) { return v < 0 ? -v : v; }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float sqrtx(float v) { return __builtin_sqrtf(v); }
inline int roundi(float v) { return (int)(v < 0 ? v - 0.5f : v + 0.5f); }
inline float sinx(float a) {
  while (a > kPi) a -= 2 * kPi;
  while (a < -kPi) a += 2 * kPi;
  if (a > kPi / 2) a = kPi - a;
  if (a < -kPi / 2) a = -kPi - a;
  const float x2 = a * a;
  return a * (1 + x2 * (-1.0f / 6 + x2 * (1.0f / 120 + x2 * (-1.0f / 5040 + x2 * (1.0f / 362880)))));
}
inline float cosx(float a) { return sinx(a + kPi / 2); }
}  // namespace ns1
