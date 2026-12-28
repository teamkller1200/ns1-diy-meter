// デモ動画のコマを作る: 走りを計算で作り、あとは試運転ページと同じ入り口からcore/を動かして、描いた画素をそのまま書き出す。
// ./demo 記録.csv > 画面.yuv   （800x480を2倍にした1600x960、I420、60コマ/秒）
// 2倍なので色の画素も元の1ドットに1つずつ当たり、4:2:0でもにじまない
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "../../sim/wasm_main.cpp"
static const double kP[][2] = {{0, 0}, {2000, 0.7}, {4000, 1.6}, {6000, 2.6}, {7500, 4.0}, {8500, 5.4}, {9500, 6.4}, {10500, 6.9}, {11500, 6.5}, {12200, 5.6}, {13000, 3.0}, {20000, 0}};   // 仮の出力(kW)。約9馬力、高回転型
static double power(double r) { for (int i = 1; i < 12; i++) if (r < kP[i][0]) return kP[i - 1][1] + (kP[i][1] - kP[i - 1][1]) * (r - kP[i - 1][0]) / (kP[i][0] - kP[i - 1][0]); return 0; }
static double ratio(int g) { const Config& c = meter.config(); return c.primary * c.gear[g - 1] * c.teeth_rear / c.teeth_front; }
static double sync(int g, double v) { return v * 60 / (meter.config().rear_mm / 1000.0) * ratio(g); }
static FILE* lg;
static int frame;
static double rate = 1;                              // 1コマで進む時間。1で等速、0.5で半分の速さ
static double T, v, rpm, thr, water = 52, volt = 12.6;
static int gear; static bool eng, neutral = true, beam, slip; static int turn; static const char* cap = "std";
static uint8_t yuv[1600 * 960 * 3 / 2];
static void emit() {
  uint8_t *Y = yuv, *U = yuv + 1600 * 960, *V = U + 800 * 480;
  for (int i = 0; i < 800 * 480; i++) {
    const double r = fb[i * 4], g = fb[i * 4 + 1], b = fb[i * 4 + 2], y = 0.2126 * r + 0.7152 * g + 0.0722 * b;   // BT.709
    const uint8_t yy = (uint8_t)lround(16 + y * 219 / 255);
    U[i] = (uint8_t)lround(128 + (b - y) / 1.8556 * 224 / 255); V[i] = (uint8_t)lround(128 + (r - y) / 1.5748 * 224 / 255);
    uint8_t* p = Y + (i / 800) * 3200 + (i % 800) * 2; p[0] = p[1] = p[1600] = p[1601] = yy;
  }
  fwrite(yuv, 1, sizeof yuv, stdout);
}
static void tick(double brake = 0) {                 // 1/60秒進めて1コマ書く
  const double dt = rate / 60.0, sub = dt / 10;
  for (int i = 0; i < 10; i++) {
    double F = -(v > 0.05 ? 25 + 0.5 * 1.2 * 0.36 * v * v : 0) - (v > 0.05 ? brake * 170 : 0);
    if (gear && !slip) { rpm = sync(gear, v); F += thr * power(rpm) * 850 / fmax(v, 2) - (1 - thr) * 1.3 * ratio(gear) / 0.294 * fmin(1, rpm / 6000); }
    else if (gear) F += thr * power(rpm) * 850 / fmax(v, 3.2);
    v = fmax(0, v + F / 172 * sub);
  }
  water += (74 - water) * dt / 30; volt += ((eng ? 13.9 : 12.4) - volt) * dt * 2;
  T += dt;
  set_engine((float)(eng ? rpm : 0), 1, 0); set_speed((float)(v * 3.6), 1); set_inputs((float)water, (float)volt, 9);
  const bool f = fmod(T, 0.7) < 0.35;
  set_lamps(turn < 0 && f, turn > 0 && f, beam, neutral, 0);
  step((float)(rate * 1000 / 60)); while (phone_tx() >= 0) {}
  render();
  fprintf(lg, "%d,%.1f,%.3f,%.2f,%d,%d,%d,%d,%d,%d,%s,%d,%d\n", frame++, eng && rate == 1 ? rpm : 0, thr, v * 3.6, gear, view.gear, view.speed, view.zone, view.zone_on, (int)view.layout, cap, (int)view.odo_100m, stat(2));
  emit();
}
static void run(double s, double br = 0) { for (int i = 0; i < lround(s * 60 / rate); i++) tick(br); }
static void free_rev(double to, double tau, double s, double open) { thr = open; for (int i = 0; i < lround(s * 60 / rate); i++) { rpm += (to - rpm) * (1 - exp(-rate / 60.0 / tau)); tick(); } }
static void shift(int g, double s, double br = 0) {  // クラッチを切って、次の段の回転に合わせる
  const double r0 = rpm; const int n = (int)lround(s * 60); slip = true; thr = 0;
  for (int i = 1; i <= n; i++) { const double x = i / (double)n; rpm = r0 + (sync(g, v) - r0) * x * x * (3 - 2 * x); tick(br); }
  gear = g; slip = false;
}
static void pull(double to, double open = 1) { while (rpm < to && frame < 6000) { thr = fmin(open, fmin(thr, open) + 0.12); tick(); } }
static void start(int layout) {                      // 電源を入れる。時計は17:42
  power_on(); while (phone_tx() >= 0) {}
  LineOut o; o.begin("MC"); o.add(0); o.add((int64_t)1798566120 - 1798566120 % 86400 + 17 * 3600 + 42 * 60 + 35); const int n = o.end();
  for (int i = 0; i < n; i++) meter.rx((uint8_t)o.data()[i]);
  set_layout(layout); T = 0;
}
// オープニングだけ: ./demo open 記録.csv 1 [0.5] > 画面.yuv   数字は速さ。続けて並べた分だけ繰り返す。0.5の分は音の記録を0にする
static void opening(double r) {
  rate = r; eng = false; rpm = 0; thr = 0; neutral = true; water = 62; volt = 12.4;
  for (int i = 0; i < 800 * 480; i++) { fb[i * 4] = 3; fb[i * 4 + 1] = 3; fb[i * 4 + 2] = 4; }
  for (int i = 0; i < 30; i++) { fprintf(lg, "%d,0,0\n", frame++); emit(); }    // 電源が入る前の黒い画面 0.5秒
  set_engine(0, 1, 0); start(1); run(2.0);
  eng = true; rpm = 300; free_rev(2000, 0.12, 0.6, 0.25); free_rev(1500, 0.25, 0.6, 0.05);
  free_rev(7500, 0.10, 0.3, 0.8); free_rev(1500, 0.30, 0.9, 0);                  // 空ぶかし
  free_rev(10800, 0.13, 0.4, 0.9); free_rev(1500, 0.32, 1.0, 0);
  thr = 0.9; for (double x = 0; x < 1; x += rate / 60 / 1.6) { rpm = 1500 + 11000 * x * x * (3 - 2 * x); tick(); }
  free_rev(12600, 0.1, 0.65, 0.9); free_rev(1500, 0.40, 1.7, 0);   // レッドまで上げて、タコの点滅を見せる
  free_rev(1500, 0.2, 0.6, 0.05);
}
int main(int, char** a) {
  if (!strcmp(a[1], "open")) { lg = fopen(a[2], "w"); fputs("frame,rpm,throttle\n", lg); for (int i = 3; a[i]; i++) opening(atof(a[i])); fclose(lg); return 0; }
  lg = fopen(a[1], "w"); fputs("frame,rpm,throttle,kmh,gear,gear_shown,kmh_shown,zone,zone_on,layout,caption,odo,errors\n", lg);
  start(1);
  run(1.7);                                          // オープニング。エンジンはまだ止まっている
  eng = true; rpm = 300; free_rev(2300, 0.12, 0.7, 0.25); free_rev(1500, 0.25, 0.7, 0.05);
  free_rev(6200, 0.09, 0.28, 0.7); free_rev(1500, 0.28, 0.75, 0);
  turn = 1; free_rev(1500, 0.2, 0.7, 0.05);
  neutral = false; gear = 1; slip = true;            // 発進。半クラッチ
  while (rpm > sync(1, v) + 40) { thr = fmin(0.55, thr + 0.03); rpm += (7300 - rpm) * 0.09; if (v > 3.4) rpm = fmax(sync(1, v), rpm); tick(); if (sync(1, v) >= rpm - 60) break; }
  slip = false; pull(10300, 0.5); turn = 0; shift(2, 0.2); pull(10900); beam = true; shift(3, 0.2); pull(11000); shift(4, 0.2); pull(8900);
  thr = 0.3; run(0.8);
  set_layout(3); cap = "sport"; run(1.5);            // スポーツに切り替え
  thr = 0; while (v * 3.6 > 49) tick(0.8);
  shift(3, 0.28); pull(11500); pull(12050, 0.75); pull(12420); shift(4, 0.2); pull(10500);
  thr = 0; run(0.5); beam = false;
  while (rpm > 7000) tick(2.2);
  shift(3, 0.25, 2.2); thr = 0; turn = -1; while (rpm > 6200) tick(2.4);
  shift(2, 0.25, 2.4); thr = 0; while (rpm > 4600) tick(2.4);
  slip = true; { while (v > 0.06) { rpm += (1500 - rpm) * 0.06; tick(2.3); } } v = 0;
  slip = false; gear = 0; neutral = true; free_rev(1500, 0.2, 1.6, 0.05); turn = 0; free_rev(1500, 0.2, 1.4, 0.05);
  fclose(lg); fprintf(stderr, "%dコマ %.1f秒\n", frame, frame / 60.0);
}
