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
  puts("トリップB: Aと別々に数えて、別々に0に戻る");
  { auto md = [](Bike& b) { b.out.clear(); b.run(0.5, 0.0); std::vector<int> v; const size_t p = b.out.rfind("$MD,d,"), e = b.out.find('*', p); if (p == std::string::npos || e == std::string::npos) return v; std::string l = b.out.substr(p + 6, e - p - 6) + ","; for (size_t i = 0, j; (j = l.find(',', i)) != std::string::npos; i = j + 1) v.push_back(atoi(l.substr(i, j - i).c_str())); return v; };
    Bike b(6); b.set(10, 254378); b.run(120, 60.0); b.run(3, 0.0); auto v = md(b); CHECK(v.size() == 18, "項目%zu個", v.size()); if (v.size() != 18) return;
    CHECK(v[2] >= 19 && v[2] <= 21 && v[15] == v[2] && abs(v[16] - 60) <= 1 && v[17] == v[12] && v[12] >= 1, "A%d B%d 平均%d 時間%d", v[2], v[15], v[16], v[17]);
    const int odo = v[1], a0 = v[2]; CHECK(b.ask("MT,5,1") == "MA,5", "-"); v = md(b); CHECK(v[15] == 0 && v[16] == 0 && v[17] == 0 && v[2] == a0 && v[1] == odo && v[12] >= 1, "Bだけ消えない A%d B%d", v[2], v[15]);
    b.run(60, 60.0); b.run(3, 0.0); v = md(b); CHECK(abs(v[15] - 10) <= 1 && abs(v[2] - 30) <= 1, "A%d B%d", v[2], v[15]);
    CHECK(b.ask("MT,5,0") == "MA,5", "-"); v = md(b); CHECK(v[2] == 0 && v[12] == 0 && abs(v[15] - 10) <= 1 && abs(v[16] - 60) <= 1, "Aだけ消えない A%d B%d", v[2], v[15]);
    b.run(60, 60.0); b.run(3, 0.0); CHECK(b.ask("MT,5") == "MA,5", "-"); v = md(b); CHECK(v[2] == 0 && abs(v[15] - 20) <= 1, "番号だけの命令はA A%d B%d", v[2], v[15]);
    CHECK(b.ask("MT,5,2") == "ME,5,3" && b.ask("MT,5,-1") == "ME,5,3" && b.ask("MT,5,x") == "ME,5,1", "おかしな番号"); v = md(b); CHECK(abs(v[15] - 20) <= 1, "おかしな番号でBが消えた");
    b.run(5, 30.0); const uint32_t bf = b.m.saved().trip_b_from_m; CHECK(b.ask("MT,6,1") == "ME,6,5" && b.m.saved().trip_b_from_m == bf, "走行中のBのリセット");
    b.run(3, 0.0); v = md(b); Bike c(6); c.t = 1; c.m.power_on(1, &b.flash); auto w = md(c); CHECK(!c.m.load_failed() && w[15] == v[15] && w[17] == v[17] && w[2] == v[2] && w[1] == v[1], "電源で変わった B%d→%d", v[15], w[15]);
    puts("  前の版の保存を読む");
    Saved o = b.flash; o.ver = 2; o.trip_b_from_m = 0; o.trip_b_ms = 0; o.crc = crc16((const uint8_t*)&o, (int)sizeof(Saved) - 2); Bike d(6); d.t = 1; d.m.power_on(1, &o); w = md(d);
    CHECK(!d.m.load_failed() && w[1] == v[1] && w[2] == v[2] && w[12] == v[12] && w[15] == 0 && w[17] == 0, "オド%d→%d A%d→%d B%d", v[1], w[1], v[2], w[2], w[15]);
    d.run(60, 60.0); d.run(3, 0.0); w = md(d); CHECK(abs(w[15] - 10) <= 1 && d.flash.ver == 3 && d.flash.odo_add_mm == o.odo_add_mm && d.flash.nrun == o.nrun && d.flash.wheel_mm == o.wheel_mm, "引き継いだ後のB%d 版%d", w[15], d.flash.ver);
    o.ver = 4; o.crc = crc16((const uint8_t*)&o, (int)sizeof(Saved) - 2); d.m.power_on(d.t, &o); CHECK(d.m.load_failed(), "知らない版を使った");
    o.ver = 2; o.crc ^= 1; d.m.power_on(d.t, &o); CHECK(d.m.load_failed(), "壊れた前の版を使った"); }
  { Bike b(6); Saved s = b.m.saved(); s.dist_mm = 999999000000ull; s.trip_from_mm = 0; s.trip_b_from_m = 5; s.trip_ms = s.trip_b_ms = 4000000000u; s.odo_add_mm = 0; s.crc = crc16((const uint8_t*)&s, (int)sizeof(Saved) - 2); b.m.power_on(b.t, &s); b.out.clear(); b.run(1, 0.0); CHECK(!b.m.load_failed(), "-");
    size_t p = 0, longest = 0; while ((p = b.out.find('$', p)) != std::string::npos) { const size_t e = b.out.find('\n', p); if (e == std::string::npos) break; longest = std::max(longest, e - p + 1); p = e; } printf("  一番大きい値の時の報告は%zu字\n", longest); CHECK(longest > 60 && longest < 200, "%zu", longest); CHECK(b.ask("MT,1,1") == "MA,1" && b.m.saved().trip_b_from_m == 999999000u, "%u", b.m.saved().trip_b_from_m); }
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
  puts("トリップAと給油までの距離の連動: どこから戻しても両方戻る。Bは単独");
  { auto away = [](Bike& b) { b.run(3, 0.0); b.set(13, 100); b.run(130, 100.0); b.run(3, 0.0); };        // 3.6kmほど走って止まる
    auto left = [](Bike& b) { return b.v.range_km; };
    for (const char* c : {"MT,7", "MT,7,0", "MF,7"}) { Bike b(6); away(b); const Saved o = b.m.saved(); CHECK(left(b) < 97 && b.v.trip_100m > 30 && o.trip_from_mm == o.fuel_from_mm, "%d", left(b)); CHECK(b.ask(c) == "MA,7", "%s", c); b.run(0.1, 0.0); const Saved& n = b.m.saved();
      CHECK(left(b) == 100 && b.v.trip_100m == 0 && b.v.trip_min == 0 && n.trip_from_mm == n.fuel_from_mm && n.trip_b_from_m == o.trip_b_from_m && n.trip_b_ms == o.trip_b_ms && n.dist_mm == o.dist_mm, "%sで両方戻らない %d", c, left(b)); }
    { Bike b(6); away(b); const int l = left(b); const uint32_t t = b.v.trip_100m; CHECK(b.ask("MT,7,1") == "MA,7", "-"); b.run(0.1, 0.0); CHECK(left(b) == l && b.v.trip_100m == t && b.m.saved().trip_b_ms == 0, "Bを戻したら給油かAが動いた");
      CHECK(b.set(14, 40) == "MA,7", "-"); b.run(0.1, 0.0); CHECK(left(b) == 40 && b.v.trip_100m == t, "残りを直接入れたらAが動いた"); b.run(75, 100.0); b.run(3, 0.0); CHECK((left(b) == 37 || left(b) == 38) && b.v.trip_100m > t, "残りを入れた後の数え方 %d", left(b));   // 満タンでない給油
      CHECK(b.set(13, 120) == "MA,7", "-"); b.run(0.1, 0.0); CHECK(left(b) == 57 || left(b) == 58, "満タンの距離を変えた時 %d", left(b)); b.set(14, 0); b.run(0.1, 0.0); CHECK(left(b) == 0 && b.v.fuel, "-"); b.ask("MT,7"); b.run(0.1, 0.0); CHECK(left(b) == 120 && !b.v.fuel && b.v.trip_100m == 0, "残りを入れた後にAを戻すと満タンにならない %d", left(b)); }
    { Bike b(6); away(b); const Saved o = b.m.saved(); b.run(1, 50.0); CHECK(b.ask("MF,7") == "ME,7,5" && b.ask("MT,7") == "ME,7,5" && b.m.saved().fuel_from_mm == o.fuel_from_mm && b.m.saved().trip_from_mm == o.trip_from_mm, "走行中に動いた"); }
    for (int ver : {2, 3}) { Bike b(6); away(b); Saved s = b.m.saved(); s.ver = (uint16_t)ver; s.trip_from_mm = s.dist_mm - 86300000 % s.dist_mm; s.fuel_from_mm = s.dist_mm - 2000000; s.crc = crc16((const uint8_t*)&s, (int)sizeof s - 2);                    // 連動する前の保存: 別々のまま読み、次に戻した時からそろう
      b.m.power_on(b.t, &s); b.run(2, 0.0); CHECK(!b.m.load_failed() && b.m.saved().trip_from_mm == s.trip_from_mm && left(b) == 98 && !b.v.trip_b && b.m.saved().trip_ms == s.trip_ms, "版%dの保存 %d", ver, left(b)); b.ask("MT,7"); b.run(0.1, 0.0); CHECK(left(b) == 100 && b.v.trip_100m == 0, "-"); }
    { Bike b(6); Saved s = b.m.saved(); s.trip_sel = 7; s.crc = crc16((const uint8_t*)&s, (int)sizeof s - 2); b.m.power_on(b.t, &s); b.run(1, 0.0); CHECK(!b.v.trip_b && !b.m.load_failed(), "おかしい値"); } }
  puts("ハンドルのボタン: 1回で標準とスポーツ、2回で出すトリップ、長押しで離すと出ているトリップ。弾み、断線、ショート、ばたつきでは何も起きない");
  { auto L = [](Bike& b) { return b.m.saved().layout; };
    auto fresh = [](Bike& b) { b.run(3, 0.0); b.run(20, 60.0); b.ask("MT,7,1"); b.run(3, 0.0); b.ask("MT,7,1"); b.run(20, 60.0); b.run(3, 0.0); };   // AとBに違う距離を入れて止まる
    auto hold = [](Bike& b, double s, double k = 0) { b.in.button = true; b.run(s, k); b.in.button = false; b.run(0.5, k); };
    auto twice = [](Bike& b, double k = 0) { b.in.button = true; b.run(0.12, k); b.in.button = false; b.run(0.15, k); b.in.button = true; b.run(0.12, k); b.in.button = false; b.run(0.5, k); };
    const int R = (int)Layout::Ride, S = (int)Layout::Sport;
    auto same = [](const Saved& a, const Saved& b) { return a.layout == b.layout && a.trip_sel == b.trip_sel && a.trip_from_mm == b.trip_from_mm && a.fuel_from_mm == b.fuel_from_mm && a.trip_b_from_m == b.trip_b_from_m && a.trip_ms == b.trip_ms && a.trip_b_ms == b.trip_b_ms; };
    { Bike b(6); fresh(b); const Saved o = b.m.saved(); const uint32_t ta = b.v.trip_100m; CHECK(ta > 5 && L(b) == R && !b.v.trip_b, "-");
      hold(b, 0.15); CHECK(L(b) == S && b.v.trip_100m == ta, "1回で替わらない %d", L(b)); hold(b, 0.5); CHECK(L(b) == R && same(o, b.m.saved()), "戻らない");
      hold(b, 1.1); CHECK(same(o, b.m.saved()), "中途半端な長さで動いた");
      twice(b); const uint32_t tb = b.v.trip_100m; CHECK(b.v.trip_b && tb < ta && tb > 1 && L(b) == R && b.v.trip_min == (int)(o.trip_b_ms / 60000) && b.v.avg_kmh > 40, "2回でBに替わらない %u %u", ta, tb);
      b.out.clear(); b.run(0.5, 0.0); { char w[40]; snprintf(w, sizeof w, "$MD,d,0,%u,%u,", b.v.odo_100m, ta); CHECK(b.out.find(w) != std::string::npos, "本体にBを出すと、スマホのAが変わる"); }
      b.run(1.5, 0.0); CHECK(b.flash.trip_sel == 1, "選んだ方が保存されない"); { Bike c(6); c.m.power_on(c.t, &b.flash); c.run(2, 0.0); CHECK(c.v.trip_b && c.v.trip_100m == tb, "電源で選んだ方が消えた"); }
      b.in.button = true; b.run(2, 0.0); CHECK(b.v.trip_100m == tb, "離す前に戻った"); b.in.button = false; b.run(0.1, 0.0);
      { const Saved& n = b.m.saved(); CHECK(b.v.trip_100m == 0 && b.v.trip_min == 0 && n.trip_b_ms == 0 && n.trip_from_mm == o.trip_from_mm && n.fuel_from_mm == o.fuel_from_mm && n.trip_ms == o.trip_ms, "Bの長押しでBだけ戻らない"); }
      b.run(0.5, 0.0); twice(b); CHECK(!b.v.trip_b && b.v.trip_100m == ta, "Aに戻らない"); const uint32_t odo = b.v.odo_100m; b.set(14, 50); hold(b, 2);
      { const Saved& n = b.m.saved(); CHECK(b.v.trip_100m == 0 && b.v.range_km == b.m.config().fuel_km && n.trip_from_mm == n.fuel_from_mm && b.v.odo_100m == odo && L(b) == R, "Aの長押しで給油の距離と一緒に戻らない %d", b.v.range_km); }
      b.run(1.5, 0.0); CHECK(b.flash.trip_from_mm == b.m.saved().trip_from_mm, "保存されない"); }
    { Bike b(6); fresh(b); b.set(1, 0); hold(b, 0.2); CHECK(L(b) == R, "数字一覧から標準へ行かない"); b.set(1, 2); hold(b, 0.2); CHECK(L(b) == R, "CDIの表示から標準へ行かない"); for (int l : {0, 2, 3}) { b.set(1, l); const bool w = b.v.trip_b; twice(b); CHECK(b.v.trip_b != w && L(b) == l, "表示%dで2回押しが効かない", l); } }
    { Bike b(6); fresh(b); const Saved o = b.m.saved(); b.in.button = true; b.run(0.12, 0.0); b.in.button = false; b.run(0.15, 0.0); hold(b, 2); CHECK(same(o, b.m.saved()), "1回押してからの長押しで何か起きた");
      b.run(2, 0.0); for (int i = 0; i < 5; i++) { b.in.button = true; b.run(0.1, 0.0); b.in.button = false; b.run(0.12, 0.0); } b.run(1, 0.0); CHECK(b.m.saved().layout == o.layout && b.m.saved().trip_from_mm == o.trip_from_mm, "連打で表示が替わった");
      b.run(5, 0.0); const bool w = b.v.trip_b; twice(b); b.in.button = true; b.run(1.8, 0.0); b.in.button = false; b.run(0.5, 0.0); CHECK(b.v.trip_b != w && b.v.trip_100m == 0, "2回押しのすぐ後の長押しが効かない"); }
    { Bike b(6); fresh(b); b.in.button = true; b.run(0.1, 0.0); b.in.button = false; b.run(0.25, 0.0); CHECK(L(b) == R, "2回目を待たずに替わった"); b.run(0.15, 0.0); CHECK(L(b) == S, "1回押しの反応が0.4秒より遅い"); }
    { Bike b(6); fresh(b); b.run(2, 40.0); const Saved o = b.m.saved(); hold(b, 0.2, 40); CHECK(L(b) == S, "走行中に表示が替わらない"); twice(b, 40); CHECK(b.v.trip_b, "走行中にA/Bが替わらない"); twice(b, 40); hold(b, 2.5, 40); auto kept = [&] { const Saved& n = b.m.saved(); return n.trip_from_mm == o.trip_from_mm && n.fuel_from_mm == o.fuel_from_mm && n.trip_b_from_m == o.trip_b_from_m; }; CHECK(kept(), "走行中にトリップが戻った");
      b.in.button = true; b.run(0.5, 40.0); b.run(3, 0.0); b.in.button = false; b.run(0.5, 0.0); CHECK(kept(), "走りながら押し始めて、止まってから離したら戻った");
      b.in.button = true; b.run(1.8, 0.0); b.run(0.6, 20.0); b.in.button = false; b.run(0.5, 20.0); CHECK(kept(), "押している間に走り出したのに戻った"); }
    { Bike b(6); fresh(b); const Saved o = b.m.saved(); b.set(9, 0); b.rpm = 1500; b.run(1, 0.0); hold(b, 2); CHECK(b.m.saved().trip_from_mm == o.trip_from_mm, "速度が分からず、エンジンが回っているのに戻った"); b.rpm = 0; b.run(3, 0.0); hold(b, 2); CHECK(b.v.trip_100m == 0, "エンジンを止めても戻せない"); }
    for (int l : {1, 3}) { Bike b(6); b.set(1, l); b.run(3, 0.0); b.run(17.5, [](double x) { return 118 * (1 - exp(-x / 9)); }); b.run(3, [](double x) { return std::max(0.0, 100 - 40 * x); }); const Saved o = b.m.saved(); for (int i = 0; i < 40 && b.v.speed; i++) b.run(0.1, 0.0); if (b.v.run_show) { hold(b, 1.7); const bool done = b.m.saved().trip_from_mm != o.trip_from_mm; CHECK(done == (l == 1), "0-100の結果が出ている間の長押し 表示%d", l); } else CHECK(false, "結果が出ていない"); }
    { Bike b(6); fresh(b); const Saved o = b.m.saved(); const int n = b.saves; b.run(600, 0.0); CHECK(same(o, b.m.saved()) && b.saves <= n + 1, "ボタンなしで動いた"); }                    // 付いていない、断線
    { Bike b(6); fresh(b); const Saved o = b.m.saved(); b.in.button = true; b.run(600, 0.0); CHECK(same(o, b.m.saved()), "ショートで動いた"); b.in.button = false; b.run(0.5, 0.0); CHECK(same(o, b.m.saved()), "ショートが直った時に動いた");
      hold(b, 0.2); CHECK(L(b) == R, "直ってすぐ受け付けた"); b.run(4, 0.0); hold(b, 0.2); CHECK(L(b) == S, "落ち着いても受け付けない"); }
    { Bike b(6); fresh(b); const Saved o = b.m.saved(); b.in.button = true; b.run(0.12, 0.0); b.in.button = false; b.run(0.1, 0.0); b.in.button = true; b.run(30, 0.0); b.in.button = false; b.run(2, 0.0); CHECK(same(o, b.m.saved()), "1回目の後にショートして動いた"); }
    for (double s : {0.2, 2.0, 5.0}) { Bike b(6); fresh(b); const Saved sv = b.m.saved(); Saved w = sv; w.crc = crc16((const uint8_t*)&w, (int)sizeof w - 2); b.in.button = true; b.m.power_on(b.t, &w); b.run(s, 0.0); b.in.button = false; b.run(0.4, 0.0); CHECK(!b.m.load_failed() && same(sv, b.m.saved()), "押したまま電源を入れたら動いた %g秒", s); b.run(0.8, 0.0); hold(b, 0.2); CHECK(L(b) == S, "そのあと使えない"); }
    { int bad[3] = {}, miss[3] = {}; srand(21);                                                             // 弾み: 押す時と離す時に最大20msばたつく。読む間隔は8〜20ms
      for (int i = 0; i < 9000; i++) { Config c; Button k(c); k.reset(); uint64_t t = 1000; const int kind = i % 3; int got[4] = {};
        const uint64_t p = 1000000 + (uint64_t)(rnd() * 50000), h = kind == 2 ? 1700000 + (uint64_t)(rnd() * 3000000) : 100000 + (uint64_t)(rnd() * 400000), g = 100000 + (uint64_t)(rnd() * 140000), h2 = 100000 + (uint64_t)(rnd() * 300000);
        const uint64_t e[4] = {p, p + h, p + h + g, p + h + g + h2}; const int ne = kind == 1 ? 4 : 2;
        while (t < e[ne - 1] + 900000) { t += 8000 + (uint64_t)(rnd() * 12000); bool low = false; for (int q = 0; q < ne; q++) { if (t >= e[q]) low = !(q & 1); } for (int q = 0; q < ne; q++) if (t >= e[q] && t < e[q] + 20000) low = rnd() < 0.5; got[k.update(t, low)]++; }
        const int want = kind == 0 ? Button::Short : kind == 1 ? Button::Double : Button::Long; int other = 0; for (int q = 1; q < 4; q++) if (q != want) other += got[q];
        if (got[want] > 1 || other) bad[kind]++; else if (!got[want]) miss[kind]++; }
      printf("  弾みのある操作を3000回ずつ（1回、2回、長押し）: 取り違え %d %d %d、取りこぼし %d %d %d\n", bad[0], bad[1], bad[2], miss[0], miss[1], miss[2]); CHECK(bad[0] + bad[1] + bad[2] < 10 && miss[0] < 30 && miss[1] < 60 && miss[2] < 30, "-"); CHECK(!bad[0] && !bad[2], "1回か長押しの取り違え"); }
    { int e1 = 0; srand(22); Config c; Button k(c); k.reset(); uint64_t t = 1000; for (int i = 0; i < 2000000; i++) { t += 8000 + (uint64_t)(rnd() * 12000); e1 += k.update(t, rnd() < 0.02) != Button::None; } printf("  読むたびに2%%でノイズが当たる、約8時間: 動いた回数%d\n", e1); CHECK(!e1, "%d", e1); }
    for (double hz : {3.0, 10.0, 50.0}) { int n[4] = {}; srand(23); Config c; Button k(c); k.reset(); uint64_t t = 1000; double nx = 0; bool low = false;                                                                          // こすれた線が振動でGNDに触れたり離れたり
      for (int i = 0; i < 500000; i++) { t += 8000 + (uint64_t)(rnd() * 12000); while ((double)t / 1e6 > nx) { low = !low; nx += -log(1 - rnd()) / hz; } n[k.update(t, low)]++; }
      printf("  1秒に%g回の割合で触れたり離れたり、約2時間: 1回%d、2回%d、長押し%d\n", hz / 2, n[1], n[2], n[3]); CHECK(!n[3], "ばたつきで長押し %d", n[3]); CHECK(n[1] + n[2] < 30, "%d %d", n[1], n[2]); }
    { Config c; Button k(c); k.reset(); uint64_t t = 1000; int e = 0; for (int i = 0; i < 100; i++) e += k.update(t += 15000, false) != 0; for (int i = 0; i < 10; i++) e += k.update(t += 15000, true) != 0; t += 400000; for (int i = 0; i < 100; i++) e += k.update(t += 15000, i < 80) != 0; CHECK(!e, "見ていない間をはさんだ押しを数えた"); }
    { Config c; Button k(c); k.reset(); uint64_t t = 1000; int e = 0; for (int i = 0; i < 1000; i++) e += k.update(t += 15000, i > 60 && i % 60 < 10) == Button::Short; CHECK(e == 15 || e == 16, "0.9秒ごとの1回押しを取りこぼす %d", e); } }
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
