// メーター全体。回転・速度・距離・0-100・保存・スマホからの操作をまとめる。実機もブラウザもテストも、これを1つ動かすだけ。
#pragma once
#include "button.h"
#include "gauge.h"
#include "gear.h"
#include "link.h"
#include "motion.h"
namespace ns1 {
constexpr int kRuns = 10;
struct Run { uint32_t min, ms60, ms100; uint16_t id, pad; };   // min: 1970年からの分（日本時間）。時計がなければ0
struct Saved {                      // 電源を切っても残すもの。この形のまま書き込む。版3で、空けてあった2か所をトリップBに使った（大きさは版2と同じ）
  uint32_t magic; uint16_t ver, size;
  uint64_t dist_mm, trip_from_mm;   // このメーターで走った距離、トリップAを0にした時の距離
  int64_t odo_add_mm;               // オドの表示 = dist_mm + これ（最初に純正の距離に合わせる分）
  uint64_t fuel_from_mm;            // 満タンにした時の距離。トリップAを0にすると、必ず一緒にここから始まる
  uint16_t shift_first, shift_flash, water_hot, volt_low10, volt_high10, wheel_mm;
  uint8_t wheel_ppr, layout, dim, nrun;
  uint16_t next_id, fuel_km;
  uint32_t trip_ms;                 // トリップAを0にしてから走っていた時間
  // trip_sel: 本体に出すトリップ（0=A、1=B）。空けてあった所で、前の保存では必ず0
  uint8_t teeth_front, teeth_rear, trip_sel, pad; uint32_t trip_b_from_m;   // トリップBを0にした時の距離（m。mmでは32ビットに入らない）
  Run run[kRuns];                   // 新しい順
  uint32_t trip_b_ms; uint16_t pad4, crc;                            // トリップBを0にしてから走っていた時間
};
static_assert(sizeof(Saved) == 240, "保存の形に隙間がある");
class Meter {
 public:
  Meter() : gauge_(cfg_), motion_(cfg_), btn_(cfg_) { power_on(0, nullptr); }
  void power_on(uint64_t now_us, const Saved* s);  // sが壊れていれば最初の値で始め、load_failed()がtrueになる
  bool load_failed() const { return load_failed_; }
  RpmEstimator& rpm() { return gauge_.rpm(); }
  Motion& motion() { return motion_; }
  const Config& config() const { return cfg_; }
  void rx(uint8_t c) { if (i_.feed(c)) line(i_, true); }        // XIAOから来た1文字
  void rx_cdi(uint8_t c) { if (j_.feed(c)) line(j_, false); }   // CDIの信号を直接つないだ線から来た1文字。命令は受けない
  int tx();                                        // XIAOへ送る1文字。なければ-1
  const View& update(uint64_t now_us, Inputs in);  // 画面を描く直前に1回
  bool take_save(Saved* out);                      // 今すぐ書き込むべき時だけtrue
  const Saved& saved() const { return s_; }
 private:
  void apply();
  void line(const LineIn& i, bool commands);
  void send() { const int n = o_.end(); for (int i = 0; i < n; i++) if (th_ - tt_ < kTx) tx_[th_++ % kTx] = o_.data()[i]; }
  void push_status();
  bool moving() { return v_.speed > 0 || (gauge_.rpm().valid() && v_.speed < 0); }   // 速度が分からない時は、エンジンが回っていたら走行中とみなす
  void button(Button::Event e);
  uint64_t odo_mm() const { const int64_t v = (int64_t)s_.dist_mm + s_.odo_add_mm; return v < 0 ? 0 : (uint64_t)v; }
  uint32_t local_min() const { return clock_ ? (uint32_t)((clock_ + (now_ - clock_at_) / 1000000) / 60) : 0; }
  Config cfg_;
  Gauge gauge_;
  Motion motion_;
  GearEst gear_;
  Button btn_;
  Saved s_;
  View v_;
  LineIn i_, j_;
  LineOut o_;
  static constexpr uint32_t kTx = 1024;
  char tx_[kTx];
  uint32_t th_ = 0, tt_ = 0;
  uint64_t now_, clock_, clock_at_, status_at_, cdi_at_, run_at_, save_at_, saved_mm_;
  uint32_t run_ms_;
  bool fresh_;                                     // 電源を入れてから、まだ一度も動いていない
  bool dirty_, load_failed_, run_best_, was_moving_, btn_moved_;                         // btn_moved_: ボタンを押している間に走った
  CdiInfo cdi_;
  uint16_t cdi_shown_;
  uint64_t fault_at_, last_, still_at_;
  uint64_t trip_b_mm() const { const uint64_t f = (uint64_t)s_.trip_b_from_m * 1000; return s_.dist_mm > f ? s_.dist_mm - f : 0; }
  uint64_t trip_a_mm() const { return s_.dist_mm - s_.trip_from_mm; }
  void reset_trip_a() { s_.trip_from_mm = s_.fuel_from_mm = s_.dist_mm; s_.trip_ms = 0; }   // 給油までの距離と連動。どこから戻しても両方戻る
  void reset_trip_b() { s_.trip_b_from_m = (uint32_t)(s_.dist_mm / 1000); s_.trip_b_ms = 0; }
  int64_t left_mm() const { const int64_t v = (int64_t)s_.fuel_km * 1000000 - (int64_t)(s_.dist_mm - s_.fuel_from_mm); return v < 0 ? 0 : v; }
};
}  // namespace ns1
