// PCで走らせる自動テスト。外れたら行番号を出して終了コード1。
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include "../core/font_data.h"
#include "../core/mathx.h"
#include "../core/scene.h"
#include "../sim/ft81x_raster.h"
using namespace ns1;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("  NG %d行目: %s  ", __LINE__, #c); printf(__VA_ARGS__); puts(""); } } while (0)
static double rnd() { return rand() / (RAND_MAX + 1.0); }
static Config cfg;

// 文字盤の角度。scene.cppの式の写し
static float rpm_test_angle(int rpm) { const float u = ((float)rpm - 4000) / 9000; return (225 - (u < 0 ? 30 * (float)rpm / 4000 : 30 + 240 * (u * 5 / 6 + u * u / 6))) * 3.14159265f / 180; }
struct Rig {   // 決まった回転数のエンジンと60fpsの画面
  Gauge g{cfg};
  uint64_t t = 0, next = 0;
  double jitter = 0, ring = 0, stray = 0, miss = 0;   // 間隔のばらつき / 点火直後の跳ね返り / 途中のノイズ / 読み落とし の割合
  Inputs in{68, 13.8f, 9, nanv(), 600, Dim::Day, Layout::Classic};
  View v{};
  float worst = 0;                                     // 有効な時の最大のずれ（rpm）
  void run(double ms, std::function<double(double)> rpm, bool judge = true) {
    const uint64_t t0 = t, end = t + (uint64_t)(ms * 1000);
    while (t < end) {
      t += 16667;
      while (next < t) {
        const double r = rpm((next > t0 ? next - t0 : 0) / 1000.0);
        if (r <= 0) { next = t; break; }
        const double p = 60e6 / r;
        if (rnd() >= miss) {
          g.rpm().on_pulse(next);
          if (rnd() < ring) g.rpm().on_pulse(next + 40 + (uint64_t)(rnd() * 400));
        }
        const uint64_t nx = next + (uint64_t)(p * (1 + jitter * (2 * rnd() - 1)));
        if (rnd() < stray) { const uint64_t s = next + (uint64_t)(p * (0.15 + 0.7 * rnd())); if (s < nx) g.rpm().on_pulse(s); }
        next = nx;
      }
      v = g.update(t, in);
      if (judge && g.rpm().valid()) worst = maxf(worst, fabsf(g.rpm().rpm() - (float)rpm((t - t0) / 1000.0)));
    }
  }
  void run(double ms, double r, bool judge = true) { run(ms, [r](double) { return r; }, judge); }
};
int main() {
  puts("回転数: 一定");
  for (double r : {800.0, 1500.0, 3000.0, 6000.0, 8400.0, 12000.0, 13000.0}) {
    Rig k; k.run(1500, r, false); k.run(1000, r);
    CHECK(k.g.rpm().valid(), "%g", r);
    CHECK(k.worst < r * 0.005 + 5, "%g rpmでずれ %g", r, k.worst);
  }
  puts("回転数: 不揃い8% + 跳ね返り50% + 途中のノイズ5% + 読み落とし3%");
  for (double r : {1500.0, 5000.0, 9000.0, 12000.0}) {
    Rig k; k.jitter = 0.08; k.ring = 0.5; k.stray = 0.05; k.miss = 0.03;
    k.run(2000, r, false);
    int bad = 0;
    for (int i = 0; i < 600; i++) { k.worst = 0; k.run(17, r); if (!k.g.rpm().valid() || k.worst > r * 0.12) bad++; }
    CHECK(bad <= 12, "%g rpm: 600コマ中 %d コマ外れ", r, bad);
    printf("  %5g rpm: 600コマ中、12%%以上外れたか出せなかったのは%dコマ\n", r, bad);
  }
  puts("回転数: 追従（0.8秒で3000→11000、0.6秒で戻る）");
  { Rig k; k.run(2000, 3000, false);
    k.run(800, [](double ms) { return 3000 + 10 * ms; }); CHECK(k.worst < 700, "上がりの遅れ %g", k.worst); printf("  上がりの遅れ 最大%.0f rpm\n", k.worst);
    k.worst = 0; k.run(600, [](double ms) { return 11000 - 13.3 * ms; }); CHECK(k.worst < 1100, "下がりの遅れ %g", k.worst); printf("  下がりの遅れ 最大%.0f rpm\n", k.worst);
    CHECK(k.g.rpm().valid(), "途中で見失った"); }
  puts("回転数: 2倍・半分で固まらない");
  for (double f : {0.5, 2.0}) { Rig k; k.run(2000, 5000, false); k.run(600, 5000 * f, false); k.run(300, 5000 * f);
    CHECK(k.g.rpm().valid() && k.worst < 200, "x%g ずれ %g", f, k.worst); }
  puts("信号切れ: 8400回転で断線");
  { Rig k; k.run(3000, 8400, false); CHECK(abs(k.v.rpm_digits - 8400) <= 10, "%d", k.v.rpm_digits);
    k.run(150, 0.0, false);
    CHECK(k.v.signal == Signal::Lost, "%d", (int)k.v.signal); CHECK(k.v.rpm_digits == -1, "%d", k.v.rpm_digits); CHECK(k.v.lamps == 0, "%d", k.v.lamps);
    CHECK(k.v.ign == 1, "%d", k.v.ign);
    k.run(500, 0.0, false); CHECK(k.v.needle_rpm < 0, "%g", k.v.needle_rpm);
    k.next = k.t; k.run(400, 6000, false); CHECK(abs(k.v.rpm_digits - 6000) <= 30, "復帰 %d", k.v.rpm_digits); }
  puts("エンジン停止: 1500回転から止めた時は警告しない");
  { Rig k; k.run(3000, 1500, false); k.run(600, 0.0, false); CHECK(k.v.signal == Signal::Stopped && !k.v.ign && k.v.rpm_digits == -1, "%d", (int)k.v.signal); }
  puts("一度も回っていない: 数字を出さない");
  { Rig k; k.run(3000, 0.0, false); CHECK(k.v.signal == Signal::Waiting && k.v.rpm_digits == -1 && !k.v.ign, "%d", (int)k.v.signal); }
  puts("でたらめなノイズだけ: もっともらしい数字を出し続けない");
  { int shown = 0, n = 0; for (int s = 0; s < 20; s++) { Rig k; for (int i = 0; i < 300; i++) { uint64_t e = k.t + 16667;
        while (k.next < e) { k.g.rpm().on_pulse(k.next); k.next += 4000 + (uint64_t)(-log(1 - rnd()) * 20000); }
        k.t = e; k.v = k.g.update(k.t, k.in); n++; if (k.v.rpm_digits >= 0) shown++; } }
    printf("  数字が出たのは%.1f%%のコマ\n", 100.0 * shown / n); CHECK(shown < n * 0.05, "%d/%d", shown, n); }
  puts("起動の針の往復");
  { Rig k; float mx = 0; bool dig = false; while (k.t < 1700000) { k.run(16, 0.0, false); mx = maxf(mx, k.v.needle_rpm); dig |= k.v.rpm_digits >= 0; CHECK(!k.v.water_hot && !k.v.volt_bad, "-"); }
    CHECK(mx > k.v.scale_max - 500 && mx < k.v.scale_max + 400, "%g", mx); CHECK(!dig, "往復中に数字が出た"); }
  puts("最高回転: ノイズは記録しない、本物は残る");
  { Rig k; k.ring = 0.5; k.stray = 0.05; k.run(8000, 6000, false); CHECK(k.v.peak_rpm <= 6300, "%d", k.v.peak_rpm);
    k.ring = k.stray = 0; k.run(500, 10900, false); k.run(2000, 4000, false); CHECK(k.v.peak_rpm == 10900, "%d", k.v.peak_rpm);
    k.g.reset_peak(); k.run(200, 4000, false); CHECK(k.v.peak_rpm == 4000, "%d", k.v.peak_rpm); }
  puts("シフトランプ");
  { struct { double r; int n; } c[] = {{5000, 0}, {6000, 1}, {8400, 9}, {11700, 20}};
    for (auto& q : c) { Rig k; k.run(3000, q.r, false); CHECK(k.v.lamps == q.n, "%g→%d", q.r, k.v.lamps); }
    Rig k; k.run(3000, 12200, false); int off = 0; for (int i = 0; i < 60; i++) { k.run(16, 12200, false); off += k.v.lamps_flash_off; } CHECK(off > 15 && off < 45, "%d", off); }
  puts("水温・電圧の警告");
  { Rig k; k.run(3000, 5000, false); k.in.water_c = 111; k.run(4000, 5000, false); CHECK(k.v.water_hot, "-"); { int off = 0; Rig h; h.run(3000, 5000, false); h.in.water_c = 114; h.run(2000, 5000, false); for (int i = 0; i < 100; i++) { h.run(17, 5000, false); off += !h.v.water_lamp; } CHECK(off > 20 && off < 80, "点滅しない %d", off); h.run(7000, 5000, false); off = 0; for (int i = 0; i < 100; i++) { h.run(17, 5000, false); off += !h.v.water_lamp; } CHECK(!off && !h.v.volt_lamp, "点きっぱなしにならない %d", off); }
    k.in.water_c = 108; k.run(4000, 5000, false); CHECK(k.v.water_hot, "108℃で消えた"); k.in.water_c = 106; k.run(4000, 5000, false); CHECK(!k.v.water_hot, "106℃で消えない");
    k.in.volt = 9.5f; k.run(1000, 5000, false); CHECK(!k.v.volt_bad && !k.v.volt_lamp, "始動の1秒で点いた"); k.in.volt = 13; k.run(1000, 5000, false);
    k.in.volt = 11.2f; k.run(5000, 5000, false); CHECK(k.v.volt_bad, "-");
    k.in.volt = 15.6f; k.run(6000, 5000, false); CHECK(k.v.volt_bad, "-"); }
  puts("センサー未接続・故障は「--」");
  for (float bad : {nanv(), -60.0f, 300.0f}) { Rig k; k.in.water_c = bad; k.in.volt = bad; k.in.air_c = bad; k.in.clock_min = -1; k.run(3000, 5000, false); CHECK(!k.v.water_ok && !k.v.volt_ok && !k.v.air_ok && k.v.clock_min < 0 && !k.v.water_hot, "%g", bad); }
  puts("回転数の数字のなめらかさ");
  { Rig k; k.jitter = 0.01; k.run(2500, 3000, false); int last = k.v.rpm_digits, step = 0, lag = 0, back = 0;
    for (int i = 0; i < 90; i++) { const double r = 3000 + 8000.0 * i / 90; k.run(16, r, false); const int d = k.v.rpm_digits; if (abs(d - last) > step) step = abs(d - last); if (d < last - 20) back++; if (abs(d - (int)r) > lag) lag = abs(d - (int)r); last = d; }
    printf("  1.5秒で3000→11000: 1コマの変化 最大%d、遅れ 最大%d、逆戻り %d\n", step, lag, back); CHECK(step <= 300 && lag <= 900 && back == 0, "%d %d %d", step, lag, back);
  }
  // 一定の回転でのゆれは乱数しだいなので、種を20通り試す（300通りでの最大は1500で14、6000で26、10000で38）
  for (double r : {1500.0, 6000.0, 10000.0}) { int worst = 0; bool off = false;
    for (unsigned sd = 0; sd < 20; sd++) { srand(sd); Rig k; k.jitter = 0.01; k.run(2500, 3000, false); k.run(2500, r, false); int lo = 99999, hi = 0;
      for (int i = 0; i < 300; i++) { k.run(16, r, false); const int d = k.v.rpm_digits; if (d < lo) lo = d; if (d > hi) hi = d; }
      if (hi - lo > worst) worst = hi - lo;
      off |= lo <= r * 0.99 || hi >= r * 1.01; }
    printf("  %.0f一定（ばらつき1%%）: 5秒のゆれ幅は最大%d\n", r, worst); CHECK(worst <= maxf(16, (float)r * 0.005f) && !off, "%d", worst); }
  puts("速度");
  { Rig k; k.run(300, 5000, false); CHECK(k.v.speed == -1, "センサーなし %d", k.v.speed);
    k.in.speed_kmh = 45.4f; k.run(1500, 5000, false); CHECK(k.v.speed == 45, "%d", k.v.speed);
    int ch = 0, last = 45; for (int i = 0; i < 100; i++) { k.in.speed_kmh = 45.5f + (i % 2 ? 0.4f : -0.4f); k.run(50, 5000, false); ch += k.v.speed != last; last = k.v.speed; } CHECK(ch <= 1, "ちらつき%d回", ch);
    k.in.speed_kmh = 0; k.run(2000, 5000, false); CHECK(k.v.speed == 0, "%d", k.v.speed);
    for (float bad : {nanv(), -5.0f, 900.0f}) { k.in.speed_kmh = bad; k.run(100, 5000, false); CHECK(k.v.speed == -1, "%g", bad); } }
  puts("夜の明るさ");
  { Rig k; k.in.dim = Dim::Auto; k.in.ambient = 0.9f; k.run(2000, 5000, false); CHECK(k.v.backlight == cfg.backlight_day, "%d", k.v.backlight);
    k.in.ambient = 0.1f; k.run(300, 5000, false); CHECK(k.v.backlight < 128 && k.v.backlight > 60, "急に変わった %d", k.v.backlight); k.run(2000, 5000, false); CHECK(k.v.backlight == cfg.backlight_night, "%d", k.v.backlight);
    k.in.ambient = 0.3f; k.run(2000, 5000, false); CHECK(k.v.backlight == cfg.backlight_night, "中間の明るさで切り替わった"); }
  puts("描画: 4つの表示×警告×回転数でFT813の上限に収まるか");
  { static DisplayList dl; static uint8_t fb[800 * 480 * 4]; int mc = 0, ml = 0, err = 0;
    for (int lay = 0; lay < 4; lay++) for (int w = 0; w < 7; w++) for (int r = -400; r <= 13400; r += 600) {
      Rig k; k.in.layout = (Layout)lay; k.run(33, 0.0, false); View v = k.v;
      v.water_hot = v.volt_bad = v.water_lamp = v.volt_lamp = w % 2; v.ign = (uint8_t)(w % 3); v.turn_l = v.turn_r = v.beam = v.neutral = v.oil = v.fuel = w % 2; v.gear = 6; v.stopped = w == 0; v.range_km = 400; v.avg_kmh = 188; v.trip_min = 5999; v.odo_100m = 9999999; v.trip_100m = 99999; v.run_show = w == 6; v.run_best = true; v.run_ms100 = 89990;
      v.cdi = CdiInfo{true, true, Signal::Ok, 13000, 255, 2, 4, 0x7FF, 14900, 330, 99999, 99999}; v.needle_rpm = (float)r; v.rpm_digits = r < 0 ? -1 : r; v.lamps = kLamps; v.peak_rpm = 14000; v.water_c = 114; v.volt_x10 = 156; v.water_bar = v.volt_bar = 1; v.air_c = -10; v.run_min = 5999; v.speed = 188; v.zone = r >= 12000 ? 2 : r >= 11500 ? 1 : 0; v.zone_on = w % 2;
      draw_scene(v, dl); const RasterStats s = ft81x_render(dl.cmd, dl.n, kFontBlob, kFontBlobSize, fb);
      if (s.commands > mc) mc = s.commands;
      if (s.max_line_clocks > ml) ml = s.max_line_clocks;
      err += s.errors + dl.overflow + (s.commands != dl.n); }
    printf("  命令 最大%d / %d（%.0f%%）、1行の処理 最大%d / 1856クロック（推定 %.0f%%）、字形 %u KB / 1024 KB\n", mc, eve::DL_MAX, 100.0 * mc / eve::DL_MAX, ml, ml / 18.56, (unsigned)(kFontBlobSize / 1024));
    CHECK(mc < 1536, "%d", mc); CHECK(ml < 1392, "%d", ml); CHECK(err == 0, "%d", err); }
  puts("標準: シフト表示は横幅いっぱい、端の色は左が緑で右が赤");
  { static DisplayList dl; static uint8_t f[800 * 480 * 4]; Rig k; k.run(33, 0.0, false); View v = k.v; v.lamps = kLamps; v.layout = Layout::Ride;
    draw_scene(v, dl); ft81x_render(dl.cmd, dl.n, kFontBlob, kFontBlobSize, f);
    CHECK(f[(9 * 800 + 3) * 4 + 1] > 100 && f[(9 * 800 + 796) * 4] > 200, "両端まで届いていない"); }
  puts("針の先は、文字盤の画像の1000回転ごとの目盛りを指す（プログラムと画像の式が同じか）");
  { static DisplayList dl; static uint8_t f[800 * 480 * 4]; Rig k; k.run(33, 0.0, false); View v = k.v; v.lamps = 0; v.needle_rpm = -400;
    for (Layout lay : {Layout::Classic, Layout::Ride}) { v.layout = lay; draw_scene(v, dl); ft81x_render(dl.cmd, dl.n, kFontBlob, kFontBlobSize, f);
      const bool b = lay == Layout::Ride; const double cx = b ? 268 : 232, cy = b ? 287 : 238.5, r = b ? 242 : 199; int hit = 0;
      for (int i = 1; i <= 13; i++) { const double u = (i - 4) / 9.0, a = (225 - (u < 0 ? 7.5 * i : 30 + 240 * (5 * u + u * u) / 6)) * M_PI / 180;
        hit += f[((int)lround(cy - r * sin(a)) * 800 + (int)lround(cx + r * cos(a))) * 4 + 1] > 50; }
      CHECK(hit == 13, "%d", hit); } }
  puts("スポーツ: 帯の先は目盛りを指し、レッドで背景が赤くなり、ランプも速度もギアも見える");
  { static DisplayList dl; static uint8_t f[800 * 480 * 4], g[800 * 480 * 4]; Rig k; k.run(33, 0.0, false); View v = k.v; v.layout = Layout::Sport; v.lamps = 0; v.lamps_flash_off = false; v.neutral = v.beam = v.turn_l = v.turn_r = v.oil = v.fuel = v.water_lamp = v.volt_lamp = false; v.ign = 0; v.stopped = false; v.gear = 3; v.speed = 88;
    auto draw = [&](uint8_t* o) { draw_scene(v, dl); ft81x_render(dl.cmd, dl.n, kFontBlob, kFontBlobSize, o); };
    auto at = [](const uint8_t* o, int x, int y) { return o + (y * 800 + x) * 4; };
    { static DisplayList a, b; v.lamps = 0; draw_scene(v, a); v.lamps = kLamps; draw_scene(v, b); CHECK(a.n == b.n && !memcmp(a.cmd, b.cmd, (size_t)a.n * 4), "シフト表示が残っている"); v.lamps = 0; }
    int hit = 0; for (int i = 1; i < 13; i++) { v.needle_rpm = (float)i * 1000; draw(f); const double u = (i - 4) / 9.0; const int x = (int)lround(2 + 796 * (u < 0 ? 7.5 * i : 30 + 240 * (5 * u + u * u) / 6) / 270); hit += at(f, x, 100)[0] > 220 && at(f, x, 100)[1] < 90 && at(f, x + 11, 100)[1] < 60 && at(f, x - 11, 100)[1] > 150 && at(f, x, 52)[0] > 180 && at(f, x, 143)[0] > 180; }
    CHECK(hit == 12, "%d", hit);
    v.needle_rpm = 12400; v.zone = 0; draw(f); CHECK(at(f, 260, 460)[0] < 10, "黒くない"); v.zone = 2; v.zone_on = false; draw(g); CHECK(!memcmp(f, g, sizeof f), "点滅の消えている側が普段と違う"); v.zone_on = true; draw(f); CHECK(at(f, 260, 460)[0] > 180 && at(f, 260, 460)[1] < 30, "赤くない");
    CHECK(at(f, 600, 100)[1] > 150 && at(f, 260, 120)[1] > 150 && at(f, 780, 100)[1] < 30 && at(f, 780, 100)[0] < 90, "赤い間に帯が埋もれる");
    struct { const char* n; bool* b; int x0, y0, x1, y1; } lm[] = {{"左", &v.turn_l, 8, 156, 52, 200}, {"右", &v.turn_r, 748, 156, 792, 200}, {"ハイビーム", &v.beam, 700, 156, 744, 200}, {"水温", &v.water_lamp, 604, 156, 648, 200}, {"電圧", &v.volt_lamp, 652, 156, 696, 200}, {"オイル", &v.oil, 704, 389, 748, 433}, {"燃料", &v.fuel, 748, 389, 792, 433}};
    for (int inv = 0; inv < 3; inv++) for (auto& l : lm) { v.zone = (uint8_t)inv; *l.b = false; draw(g); *l.b = true; draw(f); *l.b = false; int d = 0, out = 0;
      for (int y = 0; y < 480; y++) for (int x = 0; x < 800; x++) if (memcmp(at(f, x, y), at(g, x, y), 3)) { if (x >= l.x0 - 3 && x < l.x1 + 3 && y >= l.y0 - 3 && y < l.y1 + 3) d += at(f, x, y)[0] + at(f, x, y)[1] + at(f, x, y)[2] > 250; else out++; }
      CHECK(d > 200 && !out, "%s 反転%d 光った点%d 外%d", l.n, inv, d, out); }
    // どの色でも、ギア、速度、タコの数字と背景の明るさの比が4.5倍以上
    auto lum = [&](const uint8_t* c) { double l = 0; const double w[3] = {0.2126, 0.7152, 0.0722}; for (int i = 0; i < 3; i++) { const double u = c[i] / 255.0; l += w[i] * (u <= 0.04045 ? u / 12.92 : pow((u + 0.055) / 1.055, 2.4)); } return l; };
    // 色の付いた背景でも、アイコンは元の色のまま。黒い四角はなく、埋もれる色だけ形に沿って黒く縁取る
    const uint32_t lc[] = {0x2FDF6B, 0x2FDF6B, 0x4A90FF, 0xFF3B2E, 0xFF3B2E, 0xFF3B2E, 0xFFB400};
    for (int z = 1; z < 3; z++) for (int k = 0; k < 7; k++) { auto& l = lm[k]; v.zone = (uint8_t)z; v.zone_on = true; *l.b = false; draw(g); *l.b = true; draw(f); *l.b = false; int col = 0, blk = 0, corner = 0;
      for (int y = l.y0 - 2; y < l.y1 + 2; y++) for (int x = l.x0 - 2; x < l.x1 + 2; x++) { const uint8_t* q = at(f, x, y); const bool ch = memcmp(q, at(g, x, y), 3);
        col += abs(q[0] - (int)(lc[k] >> 16)) + abs(q[1] - (int)(lc[k] >> 8 & 255)) + abs(q[2] - (int)(lc[k] & 255)) < 20; blk += ch && q[0] + q[1] + q[2] < 40;
        if ((x < l.x0 + 3 || x >= l.x1 - 3) && (y < l.y0 + 3 || y >= l.y1 - 3)) corner += ch; }
      const bool line = z == 1 || lc[k] == 0xFF3B2E || lc[k] == 0x4A90FF;
      CHECK(col > 150 && corner < 12 && (line ? blk > 80 && blk < 900 : blk == 0), "%s 色%d 元の色%d 黒%d 角%d", l.n, z, col, blk, corner); }
    for (int z = 0; z < 3; z++) { v.zone = (uint8_t)z; v.gear = 4; v.speed = 88; draw(f); const double bg = lum(at(f, 260, 460));
      struct { const char* n; int x0, y0, x1, y1; } bx[] = {{"ギア", 320, 225, 480, 440}, {"速度", 620, 240, 790, 330}, {"タコの数字", 140, 8, 480, 42}, {"時計", 680, 440, 790, 474}};
      for (auto& b : bx) { double far = 1; for (int y = b.y0; y < b.y1; y++) for (int x = b.x0; x < b.x1; x++) { const double l = lum(at(f, x, y)); const double r = (l > bg ? l + 0.05 : bg + 0.05) / (l > bg ? bg + 0.05 : l + 0.05); if (r > far) far = r; } CHECK(far > 4.5, "%s 色%d 比%.1f", b.n, z, far); } } }
  puts("オープニング: 標準だけ。エンジンか車輪が動けばすぐ普段の画面、警告は隠さない");
  { static uint8_t f[800 * 480 * 4], g[800 * 480 * 4]; static DisplayList d; auto draw = [&](const View& w, uint8_t* o) { draw_scene(w, d); const RasterStats s = ft81x_render(d.cmd, d.n, kFontBlob, kFontBlobSize, o); CHECK(!s.errors && !d.overflow && s.commands < 1200 && s.max_line_clocks < 1300, "命令%d 行%d", s.commands, s.max_line_clocks); };
    auto at = [](const uint8_t* b, int x, int y) { return b + (y * 800 + x) * 4; };
    auto key_on = [] { Rig k; k.in.layout = Layout::Ride; k.in.speed_kmh = 0; k.g.power_on(0); return k; };
    Rig k = key_on(); int len = 0, lit = 0, bandmax = 0; float top = 0; bool left = false; int hidden = 0;
    for (int i = 0; i < 200; i++) { k.run(16.6, 0.0, false); const View& v = k.v; if (!v.open.on) break; len++;
      lit += v.turn_l && v.turn_r && v.beam && v.neutral && v.oil && v.fuel && v.water_lamp && v.volt_lamp && v.ign; bandmax = std::max(bandmax, v.lamps - v.open.lamp_from);
      top = std::max(top, v.needle_rpm); left |= v.sweeping != true;
      if (i % 4 == 0) { draw(v, f); if (v.open.dim < 0.01f) for (int q = std::max(0, (int)v.needle_rpm) + 900; q <= 12500; q += 100) { const float a = rpm_test_angle(q); for (float r = 172; r < 266; r += 1) { const int x = (int)(268 + r * cosf(a)), y = (int)(287 - r * sinf(a)); if (x >= 0 && x < 800 && y >= 0 && y < 480 && at(f, x, y)[0] > 40) hidden++; } } } }
    CHECK(len >= 84 && len <= 92 && lit >= 36 && bandmax == kLamps && !left && top > 12900 && !hidden, "コマ%d 全点灯%d 帯%d 針%.0f 隠し残し%d", len, lit, bandmax, top, hidden);
    { Rig a = key_on(); float p0 = rpm_test_angle(0), dv = 0, worst = 0, vmax = 0; for (int i = 0; i < 62; i++) { a.run(16.6, 0.0, false); const float x = rpm_test_angle((int)std::max(0.0f, a.v.needle_rpm)), dd = (p0 - x) * 57.3f; if (i) worst = std::max(worst, fabsf(dd - dv)); vmax = std::max(vmax, fabsf(dd)); dv = dd; p0 = x; } printf("  針は1コマに最大%.1f度、速さの変わり方は最大%.1f度\n", vmax, worst); CHECK(vmax < 27 && worst < 16, "かくつく %.1f %.1f", vmax, worst); }
    // 終わった次のコマと、出そろった最後のコマは同じ絵
    { Rig a = key_on(); a.run(1430, 0.0, false); CHECK(a.v.open.on, "早く終わった"); View w = a.v; draw(w, f); w.open = Opening(); w.sweeping = false; draw(w, g); int n = 0; for (size_t i = 0; i < sizeof f; i++) n += abs(f[i] - g[i]) > 1; CHECK(n == 0, "つなぎ目で%d点変わる", n); }
    for (double at0 : {40.0, 450.0, 1100.0}) { Rig a = key_on(); a.run(at0, 0.0, false); CHECK(a.v.open.on, "出ない"); a.run(250, 1800, false); CHECK(!a.v.open.on && !a.v.sweeping && a.v.rpm > 1000, "%.0fmsでかけても消えない", at0); a.run(500, 0.0, false); CHECK(!a.v.open.on, "止まったらまた出た"); }
    { Rig a = key_on(); a.run(300, 0.0, false); a.in.speed_kmh = 42; a.run(17, 0.0, false); CHECK(!a.v.open.on, "走っているのに出る"); }
    { Rig a = key_on(); a.in.water_c = 114; a.in.neutral = true; a.run(100, 0.0, false); CHECK(!a.v.neutral && a.v.open.on && a.v.water_lamp && !a.v.volt_lamp, "水温の警告が隠れた"); draw(a.v, f); int n = 0; for (int y = 20; y < 64; y++) for (int x = 604; x < 648; x++) n += at(f, x, y)[0] > 200; CHECK(n > 100, "水温のランプが薄い %d", n); }
    for (Layout l : {Layout::Sport, Layout::Classic, Layout::Cdi}) { Rig a = key_on(); a.in.layout = l; bool o = false; for (int i = 0; i < 60; i++) { a.run(16.6, 0.0, false); o |= a.v.open.on; } CHECK(!o && a.v.sweeping, "標準以外で出た"); a.run(200, 1800, false); CHECK(!a.v.sweeping, "かけても往復が続く"); } }
  puts("標準の文字盤: 0から針までだけ光る。針より先は、にじみなしの暗いグレーで読める");
  { static uint8_t f[800 * 480 * 4], g[800 * 480 * 4]; static DisplayList d; auto draw = [&](const View& w, uint8_t* o) { draw_scene(w, d); const RasterStats s = ft81x_render(d.cmd, d.n, kFontBlob, kFontBlobSize, o); CHECK(!s.errors && !d.overflow && s.max_line_clocks < 1500, "行%d", s.max_line_clocks); };
    auto px = [](const uint8_t* b, float r, float a) { return b + ((int)lroundf(287 - r * sinf(a)) * 800 + (int)lroundf(268 + r * cosf(a))) * 4; };
    Rig k; k.in.layout = Layout::Ride; k.in.speed_kmh = 60; k.run(2500, 8000, false); View v = k.v; int bad = 0, n = 0;
    for (int nd = -450; nd <= 13000; nd += 430) { v.needle_rpm = (float)nd; draw(v, f);
      for (int t = 4000; t <= 13000; t += 1000) { const float a = rpm_test_angle(t), gap = (rpm_test_angle(nd) - a) * 57.3f; if (fabsf(gap) < 5) continue;   // 1000ごとの太い目盛りの真ん中
        const int b = px(f, 252, a)[0]; n++; bad += gap < 0 ? b < 235 : b < 50 || b > 75; }
      for (int t = 11550; t < 12000; t += 50) { const float a = rpm_test_angle(t), gap = (rpm_test_angle(nd) - a) * 57.3f; if (fabsf(gap) < 5) continue; const uint8_t* c = px(f, 258, a); n++; bad += c[0] < c[1] * 2 || (gap > 0 && c[0] > 80); } }
    CHECK(!bad && n > 400, "%d点中%dが違う", n, bad);
    // 針より先には、暗いグレー以上に明るい所も、にじみもない
    v.needle_rpm = -450; draw(v, f); int glow = 0, grey = 0; for (int y = 30; y < 380; y++) for (int x = 10; x < 460; x++) { const float r = hypotf((float)x - 268, 287 - (float)y); if (r < 146 || r > 264 || (x < 200 && y > 330)) continue; const int b = f[(y * 800 + x) * 4]; grey += b > 45; glow += (b > 6 && b < 22) || (b > 75); } CHECK(grey > 4000 && glow == 0, "にじみ%d 字%d", glow, grey);
    // アイドリングの揺れ（±40回転）で替わるのは、針のそばだけ
    v.needle_rpm = 1460; draw(v, f); v.needle_rpm = 1540; draw(v, g); int far = 0; const float am = rpm_test_angle(1500); for (int y = 0; y < 480; y++) for (int x = 0; x < 530; x++) if (memcmp(f + (y * 800 + x) * 4, g + (y * 800 + x) * 4, 3)) { const float a = atan2f(287 - (float)y, (float)x - 268), r = hypotf((float)x - 268, 287 - (float)y); float da = (a < -1.7f ? a + 6.2831853f : a) - am; far += r > 60 && fabsf(da * 57.3f) > 8 && r * fabsf(da) > 14; } CHECK(!far, "離れた所が%d点ちらつく", far); }
  puts("標準のレッド: 12000でタコだけが明滅。暗い側でも針は追え、速度やオドやランプは変わらない");
  { static uint8_t f[800 * 480 * 4], g[800 * 480 * 4]; static DisplayList d; auto draw = [&](const View& w, uint8_t* o) { draw_scene(w, d); const RasterStats s = ft81x_render(d.cmd, d.n, kFontBlob, kFontBlobSize, o); CHECK(!s.errors && !d.overflow && s.max_line_clocks < 1500 && s.commands < 1536, "行%d", s.max_line_clocks); };
    Rig k; k.in.layout = Layout::Ride; k.in.speed_kmh = 68; k.in.beam = true; k.in.water_c = 114; k.run(12000, 11700, false); CHECK(k.v.zone != 2 && !k.v.lamps_flash_off, "早い");
    // 11800からレブメーター、12000からタコ。拍子は乱れない
    int run = 0, lo = 99, hi = 0, all = 0, bar = 0, mis = 0, n = 0; bool on = true; k.run(17, 11900, false); on = k.v.zone_on; CHECK(on, "点いた側から始まらない");
    for (int i = 0; i < 240; i++) { k.run(16.6, i < 60 ? 11900 : 12300, false); run++; if (k.v.zone_on != on) { on = !on; if (n++) { lo = std::min(lo, run); hi = std::max(hi, run); } run = 0; } bar += k.v.lamps_flash_off; all += k.v.zone == 2 && !k.v.zone_on; if (i > 70) mis += k.v.lamps_flash_off != !k.v.zone_on; if (i < 55) CHECK(k.v.zone != 2, "11900でタコが点滅"); }
    CHECK(lo == 4 && hi == 4 && bar > 100 && all > 80 && !mis, "%d〜%dコマ 帯%d タコ%d ずれ%d", lo, hi, bar, all, mis);
    View v = k.v; v.zone = 2; v.water_lamp = true; v.zone_on = true; draw(v, f); v.zone_on = false; v.lamps_flash_off = true; draw(v, g); double a = 0, b = 0; int out = 0, bar2 = 0;
    for (int i = 0; i < 800 * 480; i++) { const int x = i % 800, y = i / 800; const bool diff = memcmp(f + i * 4, g + i * 4, 3) != 0; if (y < 14) { bar2 += diff; continue; } const bool dial = std::hypot(x - 268.0, y - 287.0) < 274, odo = x > 190 && x < 346 && y > 385; if (!dial || odo) out += diff; else { a += f[i * 4 + 1] - 3; b += g[i * 4 + 1] - 3; } }   // 3は背景
    auto mx = [&](int x0, int y0, int x1, int y1) { int m = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) m = std::max(m, (int)g[(y * 800 + x) * 4 + 1]); return m; };
    const int nd = mx(290, 290, 420, 360), n8 = mx(225, 74, 255, 102); CHECK(b < a * 0.3 && !out && bar2 > 1000 && nd > 45 && nd < 90 && n8 > 45 && n8 < 90, "明暗%.2f タコの外%d 帯%d 針%d 数字%d", b / a, out, bar2, nd, n8);
    k.run(200, 11600, false); CHECK(k.v.zone == 2, "すぐ消えた"); k.run(500, 11600, false); CHECK(k.v.zone != 2, "消えない"); draw(k.v, f); v = k.v; v.zone_on = !v.zone_on; draw(v, g); CHECK(!memcmp(f, g, sizeof f), "レッド以外で明滅する"); }
  puts("画面の色: 11500でオレンジ、12000で赤の点滅。入る時はすぐ、境目で揺れてもばたつかない");
  { Rig k; k.run(3000, 11300, false); CHECK(k.v.zone == 0, "%d", k.v.zone); k.run(300, 11700, false); CHECK(k.v.zone == 1, "%d", k.v.zone); k.run(300, 12300, false); CHECK(k.v.zone == 2, "%d", k.v.zone);
    int ch = 0, last = 2; for (int i = 0; i < 40; i++) { k.run(100, i % 2 ? 12150 : 11600, false); ch += k.v.zone != last; last = k.v.zone; } CHECK(ch == 0, "赤が%d回変わった", ch);
    k.run(700, 11600, false); CHECK(k.v.zone == 1, "オレンジに戻らない %d", k.v.zone);
    ch = 0; last = 1; for (int i = 0; i < 40; i++) { k.run(100, i % 2 ? 11650 : 11100, false); ch += k.v.zone != last; last = k.v.zone; } CHECK(ch == 0, "オレンジが%d回変わった", ch);
    k.run(700, 10900, false); CHECK(k.v.zone == 0, "黒に戻らない %d", k.v.zone);
    k.run(1000, 12300, false); int fl = 0, run = 0, lo = 99, hi = 0; bool on = k.v.zone_on; for (int i = 0; i < 600; i++) { k.run(16.6, 12300, false); run++; if (k.v.zone_on != on) { on = !on; if (fl++) { lo = std::min(lo, run); hi = std::max(hi, run); } run = 0; } }
    CHECK(fl >= 148 && fl <= 152 && lo == 4 && hi == 4, "10秒で%d回入れ替わり、%d〜%dコマ", fl, lo, hi);
    Rig q; bool r = false; for (int i = 0; i < 60; i++) { q.run(33, 0.0, false); r |= q.v.zone; } CHECK(!r, "起動の針の往復で色が変わる"); }
  puts("回転数の数字は出さない、信号切れは知らせる");
  for (Layout lay : {Layout::Classic, Layout::Ride}) { static DisplayList x, y; Rig k; k.run(33, 0.0, false); View v = k.v; v.layout = lay; v.needle_rpm = 8400; v.signal = Signal::Ok;
    v.rpm_digits = 8400; draw_scene(v, x); v.rpm_digits = 9999; draw_scene(v, y); CHECK(x.n == y.n && !memcmp(x.cmd, y.cmd, (size_t)x.n * 4), "数字で絵が変わる");
    v.signal = Signal::Lost; draw_scene(v, y); CHECK(y.n != x.n, "NO SIGNALが出ない"); }
  puts("割り込みの受け渡し");
  { static PulseQueue q; uint64_t x; int got = 0; for (int i = 0; i < 1000; i++) { q.push((uint64_t)i); if (q.pop(&x) && x == (uint64_t)i) got++; } CHECK(got == 1000, "%d", got);
    for (int i = 0; i < 200; i++) q.push(1);
    CHECK(q.overflow() == 72, "%u", q.overflow()); }
  printf("\n%d項目中 %d項目OK\n", checks, checks - fails);
  return fails ? 1 : 0;
}
