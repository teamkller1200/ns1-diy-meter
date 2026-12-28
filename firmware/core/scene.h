// Viewを FT813のディスプレイリストに変える。実機もPCプレビューも、ここが作った同じ命令列を使う。
#pragma once
#include "eve.h"
#include "gauge.h"
namespace ns1 {
struct DisplayList {
  uint32_t cmd[eve::DL_MAX];
  int n = 0;
  bool overflow = false;
  void begin() { n = 0; overflow = false; }
  void add(uint32_t c) {
    if (n < eve::DL_MAX - 1) cmd[n++] = c; else overflow = true;   // 最後の1個はDISPLAY用
  }
  void finish() { cmd[n++] = eve::DISPLAY(); }
};
void draw_scene(const View& v, DisplayList& dl);
}  // namespace ns1
