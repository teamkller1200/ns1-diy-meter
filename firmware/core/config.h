// 設定はここだけ。「仮」は実車で測るまでの置き値。
#pragma once
#include <stdint.h>
namespace ns1 {
constexpr int kLamps = 20;
enum class BtnAct : uint8_t { None, View, TripSel, TripReset };   // 何もしない、標準とスポーツの切り替え、出すトリップのA/B切り替え、出ているトリップを0に戻す（停止中だけ）
struct Config {
  // ---- 回転数 ----
  float pulses_per_rev = 1.0f;       // 仮: 2スト単気筒は普通1回転1点火。純正タコの信号線は未測定
  float rpm_scale_max = 13000.0f;    // 文字盤の最大。変えたらtools/gen_fonts.pyの文字盤の画像も合わせる
  float redline_rpm = 12000.0f;      // 仮: レッドゾーンの始まり。標準はタコメーターの点滅、スポーツは赤の点滅もここから
  float orange_rpm = 11500.0f;       // スポーツの画面が全体オレンジになる回転
  float zone_back = 300.0f;          // 色を戻すのは、これだけ下がった状態が
  uint32_t zone_hold_ms = 350;       // この時間続いてから。境目でばたつかせないため
  uint32_t red_flash_ms = 66;        // 点滅の明暗（スポーツは赤と黒）を入れ替える間隔。レブメーターの点滅も同じ。60Hzの画面で4コマずつ、1秒に約7.5回の点滅
  float rpm_plausible_max = 16000.0f;// これより速い間隔のパルスはノイズとして捨てる
  float lost_rpm = 2500.0f;          // これより上で急に途切れたら「信号切れ」、下なら「エンジン停止」
  // ---- レブメーター（シフト表示の帯、kLamps個に分割）----
  float shift_first_rpm = 5900.0f;   // 仮: 1個目
  float shift_step_rpm = 300.0f;     // 仮: 1個ごとの間隔
  int shift_yellow = 8, shift_red = 16;  // 仮: 何個目から黄色・赤か（8300回転・10700回転）
  float shift_flash_rpm = 11800.0f;  // 仮: 全部点滅
  // ---- 速度と距離 ----
  int wheel_ppr = 0;                 // 車輪1回転のパルス数（磁石の数）。0は「車輪のセンサーなし」。付けたらスマホから入れる
  int wheel_mm = 1800;               // 仮: 車輪1回転で進む距離。実車で1回転転がして測る
  // ---- ギア段数の計算と給油の目安 ----
  float primary = 4.117f;            // 諸元（1998年式）。1次減速と、1〜6速の変速比
  float gear[6] = {3.545f, 2.333f, 1.722f, 1.380f, 1.217f, 1.130f};
  int teeth_front = 15, teeth_rear = 41;  // 前は純正と違う例（自分の車体に合わせて変える）。後ろは純正の数
  int rear_mm = 1850;                // 仮: 後輪1回転の距離（100/80-17の計算値1859mmから少し引いた）
  int fuel_km = 100;                 // 満タンで走る距離の目安
  int fuel_low_km = 20;              // 残りがこれ以下でランプ
  // ---- 水温 ----
  float water_min_c = 40.0f, water_max_c = 120.0f;  // バーの範囲
  float water_hot_c = 110.0f;        // 仮: 警告とバーの赤い部分
  float water_hyst_c = 3.0f;         // 警告が消えるまでの差
  // ---- 電圧 ----
  float volt_min = 8.0f, volt_max = 16.0f;          // バーの範囲
  float volt_low = 11.8f;            // 仮: 低電圧の警告
  float volt_high = 15.0f;           // 仮: 過電圧の警告とバーの赤い部分
  float volt_hyst = 0.3f;
  uint32_t volt_warn_delay_ms = 3000;// セル始動中の一瞬の落ち込みでは鳴らさない
  // ---- ハンドルのボタン（あとから付ける。CDIのカーブ切り替えは入れない）----
  BtnAct btn_short = BtnAct::View;       // 1回押す
  BtnAct btn_double = BtnAct::TripSel;   // 2回押す
  BtnAct btn_long = BtnAct::TripReset;   // 長押しして離す
  uint32_t btn_double_ms = 300;      // 離してから、これだけ2回目を待つ。1回押しの反応はこの分だけ遅れる
  uint32_t btn_steady_ms = 40;       // これだけ同じ状態が続いたら本物。弾みとノイズを捨てる
  uint32_t btn_short_ms = 800;       // ここまでなら「短い」。長押しとの間はどちらにもしない
  uint32_t btn_long_ms = 1500, btn_stuck_ms = 6000;   // この間で離したら「長押し」。それより長いのは線のショートとみなす
  uint32_t btn_arm_ms = 500;         // 電源を入れてから、これだけ離れているのを見て受け付け始める
  uint32_t btn_bad_ms = 3000;        // ショートやばたつきの後は、これだけ落ち着くまで受け付けない
  int btn_edges_max = 12;            // 短い間に入り切りがこれを超えたら、ばたつき（0.5秒ごとに1つ忘れる）
  // ---- 見た目 ----
  uint32_t open_ms = 1450;           // 標準の、電源を入れた時の動きの長さ
  uint32_t sweep_ms = 1800;          // ほかの表示で、起動時に針が往復する時間
  uint32_t peak_confirm_ms = 60;     // この時間続いた回転だけ最高回転に記録する
  int backlight_day = 128;           // FT813のREG_PWM_DUTY（0〜128）
  int backlight_night = 14;          // 仮: 実物を見て決める
  uint32_t dim_fade_ms = 1200;
  float night_below = 0.25f, day_above = 0.40f;     // 明るさセンサーを付けた場合（0〜1）
};
}  // namespace ns1
