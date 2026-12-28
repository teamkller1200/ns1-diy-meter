// ブラウザ用の入り口。エンジンと車輪の代わりにパルスを作り、あとは実機と同じcore/をそのまま動かす。
#include "../core/font_data.h"
#include "../core/mathx.h"
#include "../core/meter.h"
#include "../core/scene.h"
#include "../xiao_bridge/ns1_ble_bridge_v2/router.h"
#include "ft81x_raster.h"
#ifdef __wasm__   // ブラウザには標準ライブラリがない。PCで動画を作る時は本物を使う
extern "C" {
void* memset(void* d, int c, __SIZE_TYPE__ n) { char* p = (char*)d; while (n--) *p++ = (char)c; return d; }
void* memcpy(void* d, const void* s, __SIZE_TYPE__ n) { char* p = (char*)d; const char* q = (const char*)s; while (n--) *p++ = *q++; return d; }
}
#endif
#define API extern "C" __attribute__((visibility("default")))
using namespace ns1;
static Meter meter;
static DisplayList dl;
static uint8_t fb[800 * 480 * 4];
static RasterStats st;
static View view;
static Saved flash;                                  // 実機のフラッシュの代わり
static bool written;
static Inputs in = {68, 13.8f, 9, __builtin_nanf(""), -1, Dim::Day, Layout::Ride};
static uint64_t now_us, next_us;
static LineSplit bridge;
static char out[4096]; static uint32_t oh, ot;                // XIAOからスマホへ
static uint64_t cdi_next; static bool cdi_on = true; static int cdi_bad; static uint32_t cdi_miss, cdi_noise;
static void to_phone(char c) { if (oh - ot < sizeof out) out[oh++ % sizeof out] = c; }
static float eng_rpm, kmh, mm;
static bool sig_on = true, noisy, wheel_on = true;
static uint32_t seed = 2463534242u;
static float rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float)(seed >> 8) / 16777216.0f; }
static void set(int key, int v) {                    // スマホと同じ命令で入れる
  LineOut o; o.begin("MS"); o.add(0); o.add(key); o.add(v);
  const int n = o.end();
  for (int i = 0; i < n; i++) meter.rx((uint8_t)o.data()[i]);
}
API uint8_t* framebuffer() { return fb; }
API void power_on() {                                // 電源の入れ直し。残るのは書き込み済みの分だけ
  meter.power_on(now_us, written ? &flash : nullptr);
  if (!written) { set(9, 6); set(10, 254378); while (meter.tx() >= 0) {} }   // 見本: 磁石6個、オド25,437.8km
}
API void phone_rx(int c) { if (bridge.feed((char)c) && to_meter(bridge.buf())) for (const char* p = bridge.buf(); ; p++) { meter.rx((uint8_t)*p); if (*p == '\n') break; } }
API int phone_tx() { for (int c; (c = meter.tx()) >= 0;) to_phone((char)c); return ot == oh ? -1 : (uint8_t)out[ot++ % sizeof out]; }
API void set_cdi(int connected, int fault) { cdi_on = connected; cdi_bad = fault; }
// 作り物のCDI: 本物と同じ形の報告だけを出す。点火時期は見本で、NS-1の値ではない
static void cdi_report() {
  const float r = eng_rpm;
  const int st = r < 200 ? 0 : !sig_on ? 4 : r < 1000 ? 2 : 3;
  const float adv = r < 3000 ? 100 + r / 60 : r < 8500 ? 150 + (r - 3000) / 110 : 200 - (r - 8500) / 45;
  if (noisy && st == 3) { cdi_noise += (uint32_t)(rnd() * 3); if (rnd() < 0.3f) cdi_miss++; }
  LineOut o; o.begin("T"); o.add((int64_t)(now_us / 1000 % 65536)); o.add(st == 3 || st == 2 ? roundi(r) : 0); o.add(st == 3 ? roundi(clampf(adv, 80, 220)) : 100);
  o.add(0); o.add(st); o.add(cdi_bad ? "0080" : st == 4 ? "0001" : "0000"); o.add(is_nan(in.volt) ? 0 : roundi(in.volt * 1000) - 300); o.add(st == 3 ? 247 + (int)(rnd() * 5) : 0); o.add(cdi_miss); o.add(cdi_noise);
  const int n = o.end();
  for (int i = 0; i < n; i++) { meter.rx((uint8_t)o.data()[i]); to_phone(o.data()[i]); }
}
API void set_engine(float rpm, int connected, int noise) { eng_rpm = rpm; sig_on = connected; noisy = noise; }
API void set_inputs(float water, float volt, float air) { in.water_c = water; in.volt = volt; in.air_c = air; }
API void set_lamps(int l, int r, int beam, int n, int oil) { in.turn_l = l; in.turn_r = r; in.beam = beam; in.neutral = n; in.oil_low = oil; }
API void set_left(int km) { set(14, km < 0 ? meter.config().fuel_km : km); }   // 給油までの残り。負なら満タン
API void set_layout(int l) { set(1, l); }
API void set_speed(float v, int connected) { kmh = v; wheel_on = connected; }
API void step(float ms) {
  const uint64_t end = now_us + (uint64_t)(ms * 1000);
  while (next_us < end) {
    if (eng_rpm < 200) { next_us = end; break; }
    const float p = 60e6f / (eng_rpm * meter.config().pulses_per_rev);
    const uint64_t t = next_us;
    next_us += (uint64_t)(p * (1 + (noisy ? 0.08f : 0.01f) * (2 * rnd() - 1)));
    if (!sig_on) continue;
    if (noisy && rnd() < 0.03f) continue;                                          // 読み落とし
    meter.rpm().on_pulse(t);
    if (noisy && rnd() < 0.5f) meter.rpm().on_pulse(t + 40 + (uint64_t)(rnd() * 400));      // 跳ね返り
    if (noisy && rnd() < 0.05f) meter.rpm().on_pulse(t + (uint64_t)(p * (0.15f + 0.7f * rnd()))); // 途中のノイズ
  }
  if (kmh > 0.5f && meter.config().wheel_ppr > 0) {                                // 車輪の磁石
    const float d = (float)meter.config().wheel_mm / (float)meter.config().wheel_ppr, us_per_mm = 3600 / kmh;
    uint64_t t = now_us;
    for (float left = (float)(end - now_us) / us_per_mm; ; ) {
      const float need = d - mm;
      if (left < need) { mm += left; break; }
      left -= need; mm = 0; t += (uint64_t)(need * us_per_mm);
      if (wheel_on) meter.motion().on_pulse(t);
    }
  }
  now_us = end;
  if (cdi_on && now_us >= cdi_next) { cdi_next = now_us + 50000; cdi_report(); }
  view = meter.update(now_us, in);
  if (meter.take_save(&flash)) written = true;
}
API void render() { draw_scene(view, dl); st = ft81x_render(dl.cmd, dl.n, kFontBlob, kFontBlobSize, fb); }
API int stat(int i) {
  switch (i) {
    case 0: return st.commands;
    case 1: return st.max_line_clocks;
    case 2: return st.errors + dl.overflow;
    case 4: return view.range_km <= meter.config().fuel_low_km;
    case 5: return (int)view.layout;
    default: return view.backlight;
  }
}
