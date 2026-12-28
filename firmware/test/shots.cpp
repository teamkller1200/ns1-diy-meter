// 画面をPPMに書き出す: ./shots 出力フォルダ
#include <stdio.h>
#include <string>
#include <vector>
#include "../core/font_data.h"
#include "../core/mathx.h"
#include "../core/scene.h"
#include "../sim/ft81x_raster.h"
using namespace ns1;
static Config cfg;
static std::vector<uint8_t> fb(800 * 480 * 4);
static void save(const std::string& f) {
  FILE* o = fopen(f.c_str(), "wb");
  fprintf(o, "P6 800 480 255\n");
  for (int i = 0; i < 800 * 480; i++) fwrite(&fb[(size_t)i * 4], 1, 3, o);
  fclose(o);
}
static void shot(const std::string& dir, const char* name, float rpm, float water, float volt, Layout l, bool cut) {
  static Gauge g(cfg);
  static DisplayList dl;
  g.power_on(0);
  Inputs in{water, volt, 9, nanv(), 17 * 60 + 42, Dim::Day, l, is_nan(water) ? nanv() : volt < 12 ? 108.0f : 62.0f};
  uint64_t t = 0, np = 0;
  const View* v = nullptr;
  for (int fr = 0; fr < 60 * 8; fr++) {
    t += 16667;
    const float r = t < 5000000 ? 10900 : rpm;
    while (np < t && !(cut && t > 7000000) && r > 0) { g.rpm().on_pulse(np); np += (uint64_t)(60e6f / r); }
    v = &g.update(t, in);
  }
  View w = *v;
  if (name[0] == 'p') { w.zone = name[1] == '1' ? 0 : name[1] < '4' ? 1 : 2; w.zone_on = true; }
  w.odo_100m = 254378; w.trip_100m = 863;                   // 見本の距離
  if (name[0] == 'g') { w.run_show = true; w.run_best = name[1] == '2'; w.run_ms100 = 14283; }
  w.gear = 4; w.range_km = 58; w.avg_kmh = 34; w.trip_min = 152;
  if (name[0] == 'p' && name[1] > '2') { w.turn_l = w.turn_r = w.beam = w.oil = w.fuel = w.water_lamp = w.volt_lamp = true; w.ign = 1; }
  if (name[0] == 'j') { w.turn_l = w.beam = w.oil = w.fuel = true; w.ign = 1; w.turn_r = w.neutral = name[1] == '2'; if (name[1] == '2') { w.speed = 0; w.stopped = w.water_lamp = w.volt_lamp = true; } }
  if (name[0] == 'i') { w.cdi = CdiInfo{true, name[1] != '2', Signal::Ok, 8400, 198, 0, 3, (uint16_t)(name[1] == '3' ? 0x80 : 0), 13500, 249, 2, 14}; if (name[1] == '3') w.ign = 2; }
  draw_scene(w, dl);
  const RasterStats s = ft81x_render(dl.cmd, dl.n, kFontBlob, kFontBlobSize, fb.data());
  printf("%-10s cmds %4d/%d  line max %4d clk (y=%d)  errors %d overflow %d\n", name, s.commands, eve::DL_MAX, s.max_line_clocks, s.max_line_y, s.errors, dl.overflow);
  save(dir + "/" + name + ".ppm");
}
int main(int, char** a) {
  const std::string d = a[1];
  shot(d, "c1", 8400, 68, 13.8f, Layout::Classic, false);   // 数字一覧
  shot(d, "w1", 8400, 114, 11.2f, Layout::Classic, false);
  shot(d, "r1", 10700, 68, 13.8f, Layout::Ride, false);     // 標準
  shot(d, "a1", 3000, 68, 13.8f, Layout::Ride, false);
  shot(d, "z1", 12500, 68, 13.8f, Layout::Ride, false);
  shot(d, "l1", 8400, 68, 13.8f, Layout::Ride, true);       // 信号切れ
  shot(d, "b1", 8400, 114, 11.2f, Layout::Ride, false);
  shot(d, "s1", 8400, 68, 11.2f, Layout::Ride, false);
  shot(d, "g1", 8400, 68, 13.8f, Layout::Ride, false);      // 0-100の結果
  shot(d, "g2", 8400, 68, 13.8f, Layout::Classic, false);
  shot(d, "i1", 8400, 68, 13.8f, Layout::Cdi, false);       // CDIの情報
  shot(d, "i2", 8400, 68, 13.8f, Layout::Cdi, false);
  shot(d, "i3", 8400, 68, 13.8f, Layout::Ride, false);      // 走行中に新しい異常
  shot(d, "j1", 8400, 68, 13.8f, Layout::Ride, false);     // ランプ
  shot(d, "j2", 1500, 68, 13.8f, Layout::Ride, false);     // 停車中、全部点灯
  shot(d, "j3", 1500, 68, 13.8f, Layout::Classic, false);
  shot(d, "p1", 9300, 68, 13.8f, Layout::Sport, false);    // スポーツ
  shot(d, "p2", 11700, 68, 13.8f, Layout::Sport, false);   // オレンジ
  shot(d, "p3", 11900, 114, 11.2f, Layout::Sport, false);
  shot(d, "p4", 12800, 114, 11.2f, Layout::Sport, false);  // 赤の点いている側
  shot(d, "n1", 8400, nanv(), nanv(), Layout::Ride, false); // センサーなし
}
