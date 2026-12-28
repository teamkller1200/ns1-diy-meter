// 配線（全部仮）。ボードと配線が決まったら書き換える。
#pragma once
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
