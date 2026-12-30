// 配線（全部仮）。ボードと配線が決まったら書き換える。
#pragma once
#include <stdint.h>
#include "driver/gpio.h"
constexpr gpio_num_t PIN_SCK = GPIO_NUM_12, PIN_MOSI = GPIO_NUM_11, PIN_MISO = GPIO_NUM_13, PIN_CS = GPIO_NUM_10, PIN_PD = GPIO_NUM_9;
// 純正タコと車輪センサーの信号は、必ず保護回路を通して3.3Vに直してから入れること。直結はボードが壊れる
constexpr gpio_num_t PIN_TACH = GPIO_NUM_4, PIN_WHEEL = GPIO_NUM_5;
// CDI基板のJ7（4極）とつなぐ。約束は ns1-diy-cdi の hardware/回路とプログラムの約束事.md v1.2
// X4: XIAO ESP32C3のD4 → PIN_XIAO_RX。 X5: PIN_XIAO_TX → メーター側の根元に1kΩ → XIAOのD5。GND共通
constexpr gpio_num_t PIN_XIAO_RX = GPIO_NUM_17, PIN_XIAO_TX = GPIO_NUM_18;
// CDI: CDIの報告（基板に直列10kΩ）。受けるだけ。なくてもXIAOが中継する
constexpr gpio_num_t PIN_CDI_RX = GPIO_NUM_16;
// 車体のランプの線（12V）。1本ずつフォトカプラを通し、点いている間だけLOWになるようにする。12Vを直接つなぐとボードが壊れる
constexpr gpio_num_t PIN_TURN_L = GPIO_NUM_1, PIN_TURN_R = GPIO_NUM_2, PIN_BEAM = GPIO_NUM_6, PIN_NEUTRAL = GPIO_NUM_7, PIN_OIL = GPIO_NUM_15;
// ハンドルのボタン（あとから付ける。2極: BTN と GND）。押すとGND。何もつながなければ、内蔵の引き上げで「押されていない」になる
// 21番の理由: 起動時に意味を持つ0/3/45/46、USBの19/20、フラッシュとPSRAMの26〜37、書き込み用の43/44を避け、電源を入れた瞬間のひげの表（データシート表2-2）にも載っていない
// 口を付ける時の保護（計算だけ、実物は未確認）。README「ハンドルのボタン」を見る。12Vを直接つなぐとボードが壊れる
constexpr gpio_num_t PIN_BUTTON = GPIO_NUM_21;
// 注意: ESPr Developer S3（USBシリアル変換ICなしの方）は、基板のLEDが6番につながっている。その基板にするなら PIN_BEAM を空いている8か14へ移すか、回路図を見て決める

// ピンの重なりと、使えないピンをコンパイル時に見つける
namespace pins {
constexpr gpio_num_t kAll[] = {PIN_SCK, PIN_MOSI, PIN_MISO, PIN_CS, PIN_PD, PIN_TACH, PIN_WHEEL, PIN_XIAO_RX, PIN_XIAO_TX, PIN_CDI_RX, PIN_TURN_L, PIN_TURN_R, PIN_BEAM, PIN_NEUTRAL, PIN_OIL, PIN_BUTTON};
constexpr bool ok() {
  uint64_t used = 1ULL << 0 | 1ULL << 3 | 3ULL << 19 | 0xFFFULL << 26 | 0xFULL << 43;
  for (gpio_num_t p : kAll) { if (used >> p & 1) return false; used |= 1ULL << p; }
  return true;
}
static_assert(ok(), "ピンが重なっているか、使えないピンを使っている");
}  // namespace pins
