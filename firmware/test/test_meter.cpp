// 距離、0-100、保存、スマホからの操作のテスト。外れたら行番号を出して終了コード1。
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <functional>
#include <string>
#include <vector>
#include "../core/meter.h"
#include "../xiao_bridge/ns1_ble_bridge_v2/router.h"
using namespace ns1;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("  NG %d行目: %s  ", __LINE__, #c); printf(__VA_ARGS__); puts(""); } } while (0)
static double rnd() { return rand() / (RAND_MAX + 1.0); }
static std::string frame(const std::string& s) { char t[8]; snprintf(t, sizeof t, "*%04X\n", crc16((const uint8_t*)s.data(), (int)s.size())); return "$" + s + t; }

struct Bike {
  Meter m;
  Inputs in{68, 13.8f, 9, NAN, -1, Dim::Day, Layout::Ride};
  uint64_t t = 1000000;
  double pos = 0, next = 0, miss = 0, noise = 0, rpm = 0; uint64_t npulse = 0;
  bool wheel = true;
  Saved flash{}; int saves = 0;
  std::string out; View v{};
  Bike(int ppr = 6, int mm = 1800) { m.power_on(t, nullptr); set(9, ppr); set(8, mm); next = rnd() * mm / ppr; out.clear(); }
  void rx(const std::string& s) { for (char c : s) m.rx((uint8_t)c); drain(); }
  void drain() { for (int c; (c = m.tx()) >= 0;) out += (char)c; }
  std::string ask(const std::string& s) {              // 返事1行の中身
    out.clear(); rx(frame(s));
    const size_t e = out.find('*'); return e == std::string::npos ? "" : out.substr(1, e - 1);
  }
  std::string set(int k, long v) { return ask("MS,7," + std::to_string(k) + "," + std::to_string(v)); }
  void run(double sec, std::function<double(double)> kmh) {
    const uint64_t t0 = t, end = t + (uint64_t)(sec * 1e6);
    while (t < end) {
      const uint64_t fr = t + 16667;
      for (; t < fr; t += 200) {
        pos += kmh((double)(t - t0) / 1e6) / 3.6 * 0.2;
        const double d = (double)m.config().wheel_mm / std::max(1, m.config().wheel_ppr);
        while (pos >= next) { next += d; if (wheel && rnd() >= miss) m.motion().on_pulse(t); if (wheel && rnd() < noise) m.motion().on_pulse(t + 60 + (uint64_t)(rnd() * 100)); }
        if (rpm > 0 && t >= npulse) { m.rpm().on_pulse(t); npulse = t + (uint64_t)(60e6 / rpm); }
      }
      v = m.update(t, in);
      Saved s; if (m.take_save(&s)) { flash = s; saves++; }
      drain();
    }
  }
  void run(double sec, double k) { run(sec, [k](double) { return k; }); }
  void launch(double tau = 9, double top = 118) { run(3, 0.0); run(25, [=](double x) { return top * (1 - exp(-x / tau)); }); run(6, [=](double x) { return std::max(0.0, 100 - 25 * x); }); }
};

struct Prof { const char* n; std::function<double(double)> v; };
static void timing() {
  puts("0-100: 発進の瞬間からの本当の時間とのずれ（磁石の位置は±3%ずらす、GPSは±0.4km/hふらつく）");
  auto pw = [](double x) { return 118 * (1 - exp(-std::max(0.0, x) / 9)); };
  const std::vector<Prof> ps = {{"一定の加速", [](double t) { return t * 100 / 12; }}, {"鈍っていく加速", pw},
    {"変速で0.3秒ずつ途切れる", [=](double t) { double x = 0, a = 0; for (double s : {1.5, 3.2, 5.4, 8.4, 12.0}) { const double e = std::min(t, s); if (e > a) x += e - a; a = s + 0.3; if (t < a) break; } if (t > 12.3) x += t - 12.3; return pw(x); }},
    {"そろっと発進", [=](double t) { return pw(t < 1 ? t * t / 2 : t - 0.5); }}};
  for (const Prof& p : ps) for (int ppr : {1, 6, 12, 0}) {
    double truth = 0; while (p.v(truth) < 100) truth += 1e-4;
    std::vector<double> er; int none = 0;
    for (unsigned sd = 0; sd < 60; sd++) {
      srand(sd); Config c; c.wheel_ppr = ppr; Motion m(c);
      const uint64_t t0 = 3000000 + (uint64_t)(rnd() * 100000);
      const double d = 1800.0 / std::max(1, ppr); double pos = rnd() * 1800, off[36];
      for (double& o : off) o = (rnd() - 0.5) * 0.06 * d;
      long k = (long)(pos / d) + 1; while (ppr && pos >= (double)k * d + off[k % ppr]) k++;
      uint64_t g = (uint64_t)(rnd() * 100000); uint32_t a = 0, b = 0; bool got = false;
      for (uint64_t t = 0; t < 40000000 && !got; t += 200) {
        const double v = t > t0 ? p.v((double)(t - t0) / 1e6) : 0; pos += v / 3.6 * 0.2;
        if (ppr) while (pos >= (double)k * d + off[k % ppr]) { m.on_pulse(t); k++; }
        else if (t >= g) { m.on_gps(t, (float)std::max(0.0, v + (rnd() - 0.5) * 0.8)); g += 100000; }
        if (t % 16600 == 0) m.tick(t);
        got = m.run().take(&a, &b);
      }
      if (got) er.push_back(b / 1000.0 - truth); else none++;
    }
    std::sort(er.begin(), er.end());
    if (er.empty()) { CHECK(false, "%s %d 計れない", p.n, ppr); continue; }
    printf("  %s %s%d個: %+.2f〜%+.2f秒\n", p.n, ppr ? "磁石" : "GPS", ppr, er.front(), er.back());
    const double lim = &p == &ps[3] ? 0.7 : ppr ? 0.3 : 0.4;
    CHECK(!none && er.front() > -lim && er.back() < lim, "計れず%d %+.2f〜%+.2f", none, er.front(), er.back());
  }
}
static void rest() {
  puts("行の検査: CDIと同じ計算");
  CHECK(crc16((const uint8_t*)"123456789", 9) == 0x29B1, "-");
  puts("距離: 1時間走って、数え間違いがないか");
  for (int ppr : {1, 6, 12}) { srand(1); Bike b(ppr); b.run(3, 0.0); const double p0 = b.pos; b.run(1200, [](double x) { return 45 + 35 * sin(x / 20); }); b.run(4, 0.0);
    const double km = (b.pos - p0) / 1e6; const double got = b.m.saved().dist_mm / 1e6; CHECK(fabs(got - km) < 0.004, "磁石%d 本当%.3f 表示%.3f", ppr, km, got); }
  { srand(2); Bike b(6); b.miss = 0.01; b.noise = 0.05; b.run(1200, [](double x) { return 45 + 20 * sin(x / 20); }); const double km = b.pos / 1e6, got = b.m.saved().dist_mm / 1e6;
    CHECK(fabs(got / km - 1) < 0.003, "読み落とし1%%とノイズ5%%: 本当%.3f 表示%.3f", km, got); CHECK(abs(b.v.speed - (int)lround(45 + 20 * sin(60.0))) <= 2, "速度%d", b.v.speed); }
  { Bike b(6); for (double k : {10.0, 40.0, 100.0}) { b.run(3, k); CHECK(abs(b.v.speed - (int)k) <= 1, "%g→%d", k, b.v.speed); } b.run(3, 0.0); CHECK(b.v.speed == 0, "%d", b.v.speed); }
  { Bike b(0); b.wheel = false; b.run(2, 0.0); CHECK(b.v.speed == -1, "センサーなしは「--」 %d", b.v.speed);
    for (int i = 0; i < 600; i++) { b.m.motion().on_gps(b.t, 60); b.run(0.1, 0.0); } CHECK(b.v.speed == 60, "GPS %d", b.v.speed); CHECK(abs((int)b.v.trip_100m - 10) <= 1, "GPSで1分60km/h = 1.0km: %u", b.v.trip_100m);
    b.run(4, 0.0); CHECK(b.v.speed == -1, "GPSが途切れたら「--」 %d", b.v.speed); }
  puts("保存: いつ電源が落ちても、オドは100mより多くは戻らない");
  { srand(3); int worst = 0; bool over = false; Bike b(6); b.set(10, 254378); uint64_t true_mm = 0; const double p0 = b.pos; b.run(2, 0.0);
    for (int i = 0; i < 40; i++) { b.run(3 + rnd() * 25, [&](double x) { return std::min(70.0, x * 12); }); true_mm = 25437800000ull + (uint64_t)(b.pos - p0);
      const Saved s = b.flash; b.m.power_on(b.t, &s); b.run(0.05, 0.0); const int64_t lost = (int64_t)true_mm - (int64_t)b.v.odo_100m * 100000; worst = std::max(worst, (int)(lost / 1000) - i * 0); if (lost < -100000) over = true; CHECK(!b.m.load_failed(), "読めない");
      b.m.power_on(b.t, &s); /* 失った分を基準からも引く */ b.pos -= (double)((int64_t)true_mm - 25437800000ll - (int64_t)s.dist_mm); b.next = b.pos + 300 * rnd(); }
    printf("  40回の電源断で、1回に戻った距離は最大%dm\n", worst); CHECK(worst <= 210 && !over, "%d", worst); }
  { Bike b(6); b.run(600, 60.0); const int per_km = (int)(b.saves / (b.m.saved().dist_mm / 1e6)); CHECK(per_km >= 9 && per_km <= 11, "書き込み 1kmに%d回", per_km); }
  { Bike b(6); b.run(60, 60.0); b.run(3, 0.0); Saved s = b.flash; ((uint8_t*)&s)[20] ^= 4; b.m.power_on(b.t, &s); CHECK(b.m.load_failed() && b.m.saved().dist_mm == 0, "壊れた保存を使った"); CHECK(b.ask("MG,1").find(",0,1,15,41,100") != std::string::npos, "スマホに知らせていない"); }
  puts("オドとトリップ");
  { Bike b(6); b.set(10, 254378); b.run(60, 60.0); b.run(3, 0.0); CHECK(b.v.odo_100m >= 254387 && b.v.odo_100m <= 254388 && b.v.trip_100m >= 9 && b.v.trip_100m <= 10, "%u %u", b.v.odo_100m, b.v.trip_100m);
    const uint32_t o = b.v.odo_100m; CHECK(b.ask("MT,5") == "MA,5", "-"); b.run(0.1, 0.0); CHECK(b.v.trip_100m == 0 && b.v.odo_100m == o, "%u %u", b.v.trip_100m, b.v.odo_100m);
    b.run(5, 30.0); CHECK(b.ask("MT,6") == "ME,6,5", "走行中のリセット"); CHECK(b.set(10, 1) == "ME,7,5", "走行中のオド変更"); CHECK(b.set(1, 0) == "MA,7", "表示の切り替えは走行中もできる"); CHECK(b.set(3, 6000) == "ME,7,5", "-"); }
  { Bike b(0); b.rpm = 1500; b.run(1, 0.0); CHECK(b.ask("MT,1") == "ME,1,5", "速度が分からずエンジンが回っている時"); b.rpm = 0; b.run(1, 0.0); CHECK(b.ask("MT,1") == "MA,1", "-"); }
  puts("0-100の記録");
  { Bike b(6); CHECK(b.ask("MC,1,1798500000") == "MA,1", "-"); b.launch(); CHECK(b.m.saved().nrun == 1, "%d件", b.m.saved().nrun); const Run r = b.m.saved().run[0];
    const double tr = 9 * log(118.0 / 18), t6 = 9 * log(118.0 / 58); CHECK(fabs(r.ms100 / 1000.0 - tr) < 0.15 && fabs(r.ms60 / 1000.0 - t6) < 0.15, "本当%.2f %.2f 記録%.2f %.2f", t6, tr, r.ms60 / 1000.0, r.ms100 / 1000.0);
    CHECK(r.min == 1798500000 / 60 || r.min == 1798500000 / 60 + 1, "日時 %u", r.min); CHECK(b.flash.nrun == 1, "保存されていない");
    char want[80]; snprintf(want, sizeof want, "MR,2,0,1,%u,%u,%u", r.min, r.ms60, r.ms100); CHECK(b.ask("MR,2,0") == want, "%s", b.ask("MR,2,0").c_str()); CHECK(b.ask("MR,3,1") == "ME,3,3", "-");
    b.launch(7); CHECK(b.m.saved().nrun == 2 && b.m.saved().run[0].ms100 < r.ms100, "2回目"); const uint32_t best = b.m.saved().run[0].ms100;
    for (int i = 0; i < 12; i++) b.launch(9.5);
    bool has = false; for (int i = 0; i < b.m.saved().nrun; i++) has |= b.m.saved().run[i].ms100 == best; CHECK(b.m.saved().nrun == 10 && has, "一番速い記録が消えた");
    const int id = b.m.saved().run[3].id; CHECK(b.ask("MX,4," + std::to_string(id)) == "MA,4" && b.m.saved().nrun == 9, "-"); CHECK(b.ask("MX,4," + std::to_string(id)) == "MA,4" && b.m.saved().nrun == 9, "送り直しで余計に消えた"); CHECK(b.ask("MX,5,0") == "MA,5" && !b.m.saved().nrun, "-"); }
  { Bike b(6); b.launch(); b.run(0.1, 0.0); Bike c(6); c.run(3, 0.0); c.run(17, [](double x) { return 118 * (1 - exp(-x / 9)); }); CHECK(c.v.run_show && c.v.run_best, "画面に出ない"); c.run(11, 99.0); CHECK(!c.v.run_show, "10秒で消えない"); }
  puts("0-100: 計測ではない走り方は記録しない");
  { Bike b(6); b.run(3, 0.0); b.run(20, [](double x) { return std::min(80.0, x * 10); }); b.run(4, [](double x) { return 80 - 20 * x; }); b.run(4, 0.0); CHECK(!b.m.saved().nrun, "80km/hまで"); }
  { Bike b(6); b.run(3, 0.0); b.run(20, 30.0); b.run(20, [](double x) { return std::min(110.0, 30 + x * 6); }); const int n = b.m.saved().nrun; if (n) { const double s = b.m.saved().run[0].ms100 / 1000.0; CHECK(s > 30, "流していた時間を抜いて記録した %.1f", s); } else CHECK(true, "-"); }
  { Bike b(6); b.run(3, 0.0); b.run(9, 8.0); b.run(20, [](double x) { return std::min(110.0, 8 + x * 8); }); CHECK(!b.m.saved().nrun, "のろのろ走りからの加速"); }
  { Bike b(6); b.run(3, 0.0); b.run(40, [](double x) { return x < 8 ? x * 9 : x < 10 ? 72 - (x - 8) * 15 : std::min(110.0, 42 + (x - 10) * 6); }); CHECK(!b.m.saved().nrun, "途中で大きく減速"); }
  puts("設定");
  { Bike b(6); CHECK(b.ask("MG,9") == "MV,9,1,1,0,5900,11800,110,118,150,1800,6,0,15,41,100", "%s", b.ask("MG,9").c_str());
    CHECK(b.set(3, 7000) == "MA,7" && b.set(4, 12000) == "MA,7", "-"); CHECK(fabs(b.m.config().shift_step_rpm - 4800.0 / 19) < 0.1, "%g", b.m.config().shift_step_rpm);
    CHECK(b.set(4, 8000) == "ME,7,3" && b.set(4, 13001) == "ME,7,3" && b.set(8, 10) == "ME,7,3" && b.set(9, 37) == "ME,7,3" && b.set(2, 3) == "ME,7,3" && b.set(99, 1) == "ME,7,11", "範囲外を受け付けた");
    CHECK(b.ask("MS,7,3") == "ME,7,1" && b.ask("MS,7,3,x") == "ME,7,1" && b.ask("MZ,7") == "ME,7,11" && b.ask("MC,7,5") == "ME,7,3", "-");
    CHECK(b.ask("MA,7").empty() == false, "-"); b.run(2, 0.0); const Saved s = b.flash; b.m.power_on(b.t, &s); CHECK(b.m.config().shift_first_rpm == 7000 && b.m.config().wheel_ppr == 6, "電源を切ったら忘れた"); }
  { Bike b(6); b.out.clear(); b.rx("$MT,1*0000\n"); b.rx("MT,1\n"); CHECK(b.out.empty(), "検査の合わない行に返事した"); }
  puts("でたらめな受信100万文字");
  { srand(5); Bike b(6); b.run(30, 50.0); b.run(3, 0.0); const Saved a = b.m.saved(); const char pool[] = "$*,MSTGRXPC0123456789ABCDEF-\n\r"; for (int i = 0; i < 1000000; i++) b.m.rx((uint8_t)(i % 3 ? pool[rand() % (sizeof pool - 1)] : rand())); const Saved c = b.m.saved();
    CHECK(a.dist_mm == c.dist_mm && a.odo_add_mm == c.odo_add_mm && a.wheel_mm == c.wheel_mm && a.shift_first == c.shift_first, "設定が変わった"); }
  puts("CDIの報告から回転数を出す");
  { Bike b(6); auto T = [&](int rpm, int st) { return frame("T,123," + std::to_string(rpm) + ",150,0," + std::to_string(st) + ",0000,13800,250,0,0"); };
    for (int i = 0; i < 40; i++) { b.rx(T(8000, 3)); b.run(0.05, 0.0); } b.run(0.1, 0.0); CHECK(b.v.signal == Signal::Ok && fabs(b.v.needle_rpm - 8000) < 60, "%g", b.v.needle_rpm);
    b.run(1.3, 0.0); CHECK(b.v.signal == Signal::Lost && b.v.ign == 1, "走行中に途切れた %d", (int)b.v.signal);
    for (int i = 0; i < 20; i++) { b.rx(T(0, 0)); b.run(0.05, 0.0); } CHECK(b.v.signal == Signal::Stopped && !b.v.ign, "普通に止まった %d", (int)b.v.signal);
    b.rpm = 5000; b.run(2, 0.0); CHECK(b.v.signal == Signal::Ok && fabs(b.v.needle_rpm - 5000) < 60, "純正タコの信号に切り替わらない %g", b.v.needle_rpm);
    b.out.clear(); for (char c : frame("MT,1")) b.m.rx_cdi((uint8_t)c); b.drain(); CHECK(b.out.empty(), "CDIの線から命令を受けた"); for (char c : T(9000, 3)) b.m.rx_cdi((uint8_t)c); b.run(0.05, 0.0); CHECK(b.v.signal == Signal::Ok, "-"); }
  { Bike b(6); auto T = [&](const char* f, int st = 3) { return frame(std::string("T,65535,8000,198,1,") + std::to_string(st) + "," + f + ",13500,249,2,14"); };
    b.run(2, 0.0); b.rx(T("0000")); b.run(0.05, 0.0); const CdiInfo c = b.v.cdi; CHECK(c.live && c.rpm == 8000 && c.adv10 == 198 && c.slot == 1 && c.state == 3 && !c.fault && !b.v.ign && c.bat_mv == 13500 && c.cap_v == 249 && c.miss == 2 && c.noise == 14, "読み取り");
    b.rx(T("0080")); b.run(0.05, 0.0); CHECK(b.v.cdi.fault == 0x80 && b.v.ign == 2, "新しい異常を知らせない %x", b.v.cdi.fault);
    for (int i = 0; i < 170; i++) { b.rx(T("0080")); b.run(0.05, 0.0); } CHECK(b.v.ign == 2 && !b.v.ign_off && b.v.cdi.fault == 0x80, "8秒後に点きっぱなしでない"); { int off = 0; b.rx(T("0082")); for (int i = 0; i < 20; i++) { b.rx(T("0082")); b.run(0.05, 0.0); off += b.v.ign_off; } CHECK(off > 4 && off < 16, "新しい異常で点滅しない %d", off); } b.rx(T("0100")); b.run(0.05, 0.0); CHECK(!b.v.ign, "停止入力で点いた"); b.rx(T("0002")); b.run(0.05, 0.0); CHECK(b.v.ign == 1, "黄色にならない");
    b.run(1.2, 0.0); CHECK(!b.v.cdi.live, "途切れても生きている扱い"); b.rx(frame("T,1,8000,198,1,3,00800,1,1,1,1")); b.rx(frame("T,1,8000")); b.run(0.05, 0.0); CHECK(!b.v.cdi.live, "形の違う行を受けた"); CHECK(b.set(1, 2) == "MA,7" && (b.run(0.05, 0.0), b.v.layout == Layout::Cdi), "CDIの表示に切り替わらない"); CHECK(b.set(1, 3) == "MA,7" && (b.run(0.05, 0.0), b.v.layout == Layout::Sport) && b.set(1, 4) == "ME,7,3", "スポーツに切り替わらない"); b.run(1.2, 0.0); Meter m2; m2.power_on(1, &b.flash); CHECK(m2.saved().layout == 3, "電源を切ると表示を忘れる"); }
  puts("ギア段数: 全部のギアを、車輪の距離のずれとノイズ入りで");
  { srand(8); const float gr[6] = {3.545f, 2.333f, 1.722f, 1.380f, 1.217f, 1.130f}; int ng = 0, wrong = 0, total = 0;
    for (double err : {0.97, 1.0, 1.03}) for (int ppr : {1, 4, 6}) {      // 設定した車輪1回転の距離のずれ
      Bike b(ppr); b.run(2.5, 0.0);
      auto rpm_at = [&](int g, double k) { return k * err / 60 * 1e6 / 1850 * 4.117 * gr[g] * 41 / 15; };
      for (int g = 0; g < 6; g++) {
        const double k0 = 7000 / rpm_at(g, 1.0), k1 = 11000 / rpm_at(g, 1.0);
        for (int i = 0; i < 40; i++) {                                     // 1つのギアで4秒の加速
          const double k = k0 + (k1 - k0) * i / 40; b.rpm = rpm_at(g, k) * (1 + 0.01 * (rnd() - 0.5)); b.run(0.1, k);
          if (i >= 8) { total++; if (b.v.gear != g + 1) { ng++; if (b.v.gear) wrong++; } }
        }
        b.rpm = 3000; b.run(0.2, k1);                                      // 変速
      }
      b.rpm = 1500; b.run(1.5, 60.0); CHECK(b.v.gear == 0, "クラッチを切っても%d速のまま", b.v.gear);
    }
    printf("  %d回中 違うギア%d回、出せない%d回\n", total, wrong, ng - wrong); CHECK(!wrong && ng < total / 20, "%d %d", wrong, ng); }
  { Bike b(6); b.run(2, 0.0); b.in.neutral = true; b.rpm = 8000; b.run(2, 50.0); CHECK(b.v.gear == 0 && b.v.neutral, "ニュートラルで段数が出た"); CHECK(b.set(11, 14) == "ME,7,5", "-"); b.run(3, 0.0); CHECK(b.set(11, 9) == "ME,7,3" && b.set(11, 14) == "MA,7" && b.set(12, 40) == "MA,7", "-"); }
  puts("給油の目安、平均速度、走行時間、車体のランプ");
  { Bike b(6); b.run(2.4, 0.0); CHECK(b.v.range_km == 100 && !b.v.fuel && b.v.stopped, "%d", b.v.range_km); CHECK(b.set(13, 40) == "MA,7", "-"); CHECK(b.set(14, 21) == "MA,7", "-"); b.run(0.1, 0.0); CHECK(b.v.range_km == 21 && !b.v.fuel, "%d", b.v.range_km);
    b.run(60, 60.0); CHECK(b.v.range_km == 20 - (b.v.trip_100m > 10) || b.v.range_km == 20, "%d", b.v.range_km); b.run(1, 60.0); CHECK(b.v.fuel && !b.v.stopped, "残り20kmで点かない %d", b.v.range_km); CHECK(b.ask("MF,7") == "ME,7,5", "走行中に満タンにできた");
    CHECK(b.v.avg_kmh >= 59 && b.v.avg_kmh <= 61 && b.v.trip_min == 1, "平均%d 時間%d", b.v.avg_kmh, b.v.trip_min); b.run(30, 0.0); CHECK(b.v.avg_kmh >= 57 && b.v.trip_min == 1, "止まっている間も数えた %d %d", b.v.avg_kmh, b.v.trip_min);
    { Bike c(6); c.t = 1; c.m.power_on(1, &b.flash); c.run(2, 0.0); CHECK(c.v.range_km <= 20 && c.v.avg_kmh == b.v.avg_kmh && c.v.trip_min == 1, "電源で消えた %d %d", c.v.range_km, c.v.avg_kmh); }
    CHECK(b.ask("MF,7") == "MA,7" && b.ask("MT,7") == "MA,7", "-"); b.run(0.1, 0.0); CHECK(b.v.range_km == 40 && !b.v.fuel && b.v.avg_kmh == 0 && b.v.trip_min == 0, "%d %d", b.v.range_km, b.v.avg_kmh);
    b.set(14, 0); b.run(0.1, 0.0); CHECK(b.v.range_km == 0, "-"); b.run(60, 60.0); CHECK(b.v.range_km == 0 && b.v.fuel, "0より下 %d", b.v.range_km); CHECK(b.set(14, 41) != "MA,7", "-"); }
  { Bike b(6); b.run(0.8, 0.0); CHECK(b.v.turn_l && b.v.turn_r && b.v.beam && b.v.neutral && b.v.oil && b.v.fuel && b.v.water_lamp && b.v.volt_lamp && b.v.ign, "電源を入れた時に全部点かない"); b.run(2, 0.0); CHECK(!b.v.turn_l && !b.v.turn_r && !b.v.beam && !b.v.neutral && !b.v.oil && !b.v.fuel, "消えない");
    b.in.turn_l = true; b.run(0.05, 0.0); CHECK(b.v.turn_l && !b.v.turn_r, "-"); b.in.oil_low = true; b.run(1, 0.0); CHECK(!b.v.oil, "揺れで点いた"); b.run(1.5, 0.0); CHECK(b.v.oil, "オイルが点かない"); b.in.oil_low = false; b.run(2, 0.0); CHECK(b.v.oil, "すぐ消えた"); b.run(2.5, 0.0); CHECK(!b.v.oil, "消えない"); }
  puts("XIAOの仕分け: メーター宛てはCDIに1文字も流れない、CDI宛ては1文字も変わらない");
  { srand(6); LineSplit s; std::string src, cdi, met, wc, wm; for (int i = 0; i < 20000; i++) { std::string l; if (rnd() < 0.5) { l = frame("MS," + std::to_string(i) + ",3,6000"); wm += l; } else { l = "W," + std::to_string(i) + ",1"; for (int k = 0; k < 31; k++) l += "," + std::to_string(rand() % 300); l = frame(l); wc += l; } src += l; if (rnd() < 0.05) src += "ごみ\n"; }
    for (char c : src) if (const int n = s.feed(c)) (to_meter(s.buf()) ? met : cdi).append(s.buf(), (size_t)n);
    CHECK(met == wm && cdi == wc, "%zu %zu", met.size(), cdi.size()); CHECK(cdi.find("$M") == std::string::npos, "-");
    s.feed('$'); s.feed('M'); s.clear(); std::string x; for (char c : frame("I,5")) if (const int n = s.feed(c)) x.assign(s.buf(), (size_t)n); CHECK(x == frame("I,5"), "切断前の残りとつながった");
    for (int i = 0; i < 100000; i++) s.feed((char)rand()); }
  { Bike b(6); b.run(10, 40.0); size_t p = 0; int n = 0; bool bad = false; while ((p = b.out.find('$', p)) != std::string::npos) { const size_t e = b.out.find('\n', p); if (e == std::string::npos) break; const std::string l = b.out.substr(p, e - p + 1); bad |= l.compare(1, 5, "MD,d,") != 0 || frame(l.substr(1, l.find('*') - 1)) != l; n++; p = e; } CHECK(!bad && n >= 48 && n <= 52, "報告%d行", n); }
}
int main(int c, char** a) {
  const int part = c > 1 ? atoi(a[1]) : 0;           // 1=0-100の精度だけ、2=それ以外、なし=全部
  if (part != 2) timing();
  if (part != 1) rest();
  printf("\n%d項目中 %d項目OK\n", checks, checks - fails);
  return fails ? 1 : 0;
}
