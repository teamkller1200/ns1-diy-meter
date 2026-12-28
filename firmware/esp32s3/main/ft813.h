// NHD-5.0-800480FT-CSXP-CTP（FT813）をSPIで動かす。【実機では一度も動かしていない】
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "driver/spi_master.h"
class Ft813 {
 public:
  bool begin();                                     // 失敗したらfalse（配線・電源・クロックを疑う）
  void write(uint32_t addr, const void* data, size_t len);
  void wr32(uint32_t addr, uint32_t v) { write(addr, &v, 4); }
  uint32_t rd32(uint32_t addr);
  void show(const uint32_t* dl, int n);             // ディスプレイリストを送って次のコマで切り替え
  void backlight(int duty);                         // 0〜128
 private:
  void host_cmd(uint8_t c);
  void clock(int hz);
  spi_device_handle_t dev_ = nullptr;
  int duty_ = -1;
};
