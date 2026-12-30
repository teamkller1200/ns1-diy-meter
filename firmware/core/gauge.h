// センサーの値を「画面に何をどう出すか」に変える。色も座標も知らない。
#pragma once
#include "rpm.h"
namespace ns1 {
enum class Layout : uint8_t { Classic = 0, Ride = 1, Cdi = 2, Sport = 3 };   // 数字一覧、標準、CDIの情報、スポーツ
enum class Dim : uint8_t { Auto = 0, Day = 1, Night = 2 };
struct CdiInfo {              // 自作CDIの報告（PROTOCOL.mdのT行）
  bool seen, live;            // 一度でも届いた / 今も届いている
  Signal sig;
  int rpm, adv10;             // 点火時期は0.1度単位、上死点前がプラス
  uint8_t slot, state;        // 使用中のカーブ 0=A。状態 0=停止 1=同期待ち 2=始動 3=運転 4=信号切れ
  uint16_t fault;             // 異常の足し合わせ
  int bat_mv, cap_v;
  uint32_t miss, noise;       // 読み落とし、ノイズ
};
struct Inputs {               // つながっていないものはNaN / -1のまま渡す
  float water_c, volt, air_c, ambient;
  int clock_min;              // 0時からの分。時計がなければ-1
  Dim dim;
  Layout layout;
  float speed_kmh = __builtin_nanf("");
  CdiInfo cdi = {};
  bool turn_l = false, turn_r = false, beam = false, neutral = false, oil_low = false;   // 車体のランプの線。点いている間true
  bool button = false;        // ハンドルのボタンの線がGNDにつながっている間true。付いていなければfalseのまま
};
struct Opening {              // 標準の画面が黒から順に出てくる途中の様子。onがfalseなら普段の画面
  bool on;
  float dim;                  // 針より先の、光っていない数字と目盛りの濃さ。振り上げの間は0（真っ黒）
  float needle, band, speed, side, dist;   // 0〜1。針、シフト表示、速度とギア、水温と電圧、距離と時計の濃さ
  int lamp_from;              // シフト表示の点いている始まり
};
struct View {
  Layout layout;
  bool sweeping;              // 電源を入れた時の動きの間
  Opening open;               // 標準だけの、電源を入れた時の動き
  float needle_rpm;           // 信号なしの時は0より下に下がる
  int rpm_digits;             // 1単位。-1は「出せない」。今の画面には出していない（針だけ）
  Signal signal;
  int lamps;                  // 点いている数 0〜kLamps
  int lamp_yellow, lamp_red;  // 色の変わり目
  bool lamps_flash_off;       // 点滅の消えている側
  uint8_t zone;               // スポーツの画面の色。0=黒 1=オレンジ（レッドの手前） 2=赤（レッドゾーン）
  bool zone_on;               // 点滅の、点いている側。標準は消えている側でタコメーターだけを暗くする
  int water_c;  bool water_ok, water_hot;  float water_bar;  // 0〜1
  int volt_x10; bool volt_ok, volt_bad;    float volt_bar;
  float water_red, volt_red;  // バーの赤い部分の始まり 0〜1
  int speed;                  // km/h。-1は「出せない」
  float rpm;                  // 計算用の回転数。読めない時は-1
  bool turn_l, turn_r, beam, neutral, oil, fuel;   // 車体のランプ。点いている間true
  int gear;                   // 1〜6。0は「わからない」
  int range_km, avg_kmh, trip_min;                 // 給油までの目安、トリップの平均速度と走行時間（分）
  bool stopped;               // 止まっている間。ギアの代わりに距離や平均を出す
  int peak_rpm;               // 0はまだなし
  uint32_t odo_100m, trip_100m;  // 100m単位。trip_100m、avg_kmh、trip_minは、出している方のトリップの分
  bool trip_b;                // 出しているのがトリップB
  bool run_show, run_best;    // 0-100の結果を出している間
  uint32_t run_ms100;
  CdiInfo cdi;
  uint8_t ign;                // 点火系のランプ。0=消灯 1=黄（注意） 2=赤（点火や充電が止まる異常）
  bool ign_off;               // 点滅の消えている側
  int clock_min, run_min, air_c;
  bool air_ok;
  bool water_lamp, volt_lamp; // 水温と電圧のランプが今光っているか。出てから8秒は点滅、そのあとは点きっぱなし
  bool blink;                 // 警告の点滅
  int backlight;              // 0〜128
  float scale_max, redline;
};
class Gauge {
 public:
  explicit Gauge(const Config& c) : cfg_(c), rpm_(c) { power_on(0); }
  void power_on(uint64_t now_us);   // 起動時の針の往復からやり直す
  void reset_peak() { peak_ = 0; }
  RpmEstimator& rpm() { return rpm_; }
  const View& update(uint64_t now_us, const Inputs& in);
 private:
  void timed(bool cond, uint32_t delay_ms, uint32_t dt, uint32_t* acc, bool* on, bool clear);
  const Config& cfg_;
  RpmEstimator rpm_;
  View v_;
  uint64_t t0_, last_;
  float needle_, vel_, peak_, peak_cand_, bl_;
  uint32_t peak_ms_, run_ms_, low_ms_, high_ms_;
  bool open_;                 // 電源を入れた時の動きの途中
  bool flash_all_;
  bool hot_, low_, high_, night_, red_, org_, flash_;
  uint32_t red_ms_, org_ms_, flash_ms_;
  int digits_;
  float wf_, vf_, sf_, df_;
  int speed_;
  uint32_t speed_ms_, oil_ms_;
  uint32_t hot_ms_, bad_ms_;
  bool oil_;
};
}  // namespace ns1
