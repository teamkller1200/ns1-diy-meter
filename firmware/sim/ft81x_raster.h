// FT813のディスプレイリストを読んで絵にするPC用の代役。公式エミュレーターではなく、使う命令だけを仕様書に沿って実装したもの。
#pragma once
#include <stdint.h>
struct RasterStats {
  int commands, max_line_clocks, max_line_y, errors;   // max_line_clocksは推定値
};
RasterStats ft81x_render(const uint32_t* dl, int n, const uint8_t* ram_g, uint32_t ram_g_size, uint8_t* rgba /*800x480x4*/);
