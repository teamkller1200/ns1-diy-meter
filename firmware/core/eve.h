// FT813 (Bridgetek EVE2) のディスプレイリスト命令。番号はFT81xのヘッダーと照合済み。
#pragma once
#include <stdint.h>
namespace eve {
constexpr uint32_t RAM_G = 0x000000, RAM_DL = 0x300000, RAM_REG = 0x302000;
constexpr uint32_t RAM_G_SIZE = 1024 * 1024;
constexpr int DL_MAX = 2048;   // 8KB / 4バイト
enum Prim : uint32_t { BITMAPS = 1, POINTS = 2, LINES = 3, LINE_STRIP = 4, RECTS = 9 };
constexpr uint32_t FMT_L4 = 2, FMT_L8 = 3;
constexpr uint32_t DISPLAY() { return 0; }
constexpr uint32_t BITMAP_SOURCE(uint32_t a) { return 1u << 24 | (a & 0x3FFFFF); }
constexpr uint32_t CLEAR_COLOR(uint32_t rgb) { return 2u << 24 | (rgb & 0xFFFFFF); }
constexpr uint32_t COLOR(uint32_t rgb) { return 4u << 24 | (rgb & 0xFFFFFF); }
constexpr uint32_t BITMAP_HANDLE(uint32_t h) { return 5u << 24 | (h & 31); }
constexpr uint32_t CELL(uint32_t c) { return 6u << 24 | (c & 127); }
constexpr uint32_t BITMAP_LAYOUT(uint32_t f, uint32_t stride, uint32_t h) { return 7u << 24 | (f & 31) << 19 | (stride & 1023) << 9 | (h & 511); }
constexpr uint32_t BITMAP_SIZE(uint32_t w, uint32_t h) { return 8u << 24 | (w & 511) << 9 | (h & 511); }  // NEAREST, BORDER
constexpr uint32_t BITMAP_SIZE_SMOOTH(uint32_t w, uint32_t h) { return BITMAP_SIZE(w, h) | 1u << 20; }  // BILINEAR
constexpr uint32_t BITMAP_SIZE_H(uint32_t w, uint32_t h) { return 41u << 24 | (w >> 9 & 3) << 2 | (h >> 9 & 3); }  // 512以上の分
constexpr uint32_t TRANSFORM_A(uint32_t v) { return 21u << 24 | (v & 131071); }   // 横の縮尺。256で等倍、128で2倍に拡大
constexpr uint32_t TRANSFORM_E(uint32_t v) { return 25u << 24 | (v & 131071); }   // 縦の縮尺
constexpr uint32_t POINT_SIZE(uint32_t r16) { return 13u << 24 | (r16 & 8191); }   // 半径 1/16px
constexpr uint32_t LINE_WIDTH(uint32_t w16) { return 14u << 24 | (w16 & 4095); }   // 半分の太さ 1/16px
constexpr uint32_t COLOR_A(uint32_t a) { return 16u << 24 | (a & 255); }
constexpr uint32_t GEQUAL = 4, EQUAL = 5, ALWAYS = 7, KEEP = 1, REPLACE = 2;
constexpr uint32_t ALPHA_FUNC(uint32_t f, uint32_t ref) { return 9u << 24 | (f & 7) << 8 | (ref & 255); }   // 濃さがrefに届かない点は描かない
constexpr uint32_t STENCIL_FUNC(uint32_t f, uint32_t ref, uint32_t mask) { return 10u << 24 | (f & 7) << 16 | (ref & 255) << 8 | (mask & 255); }   // 型紙の番号で描く所を選ぶ
constexpr uint32_t STENCIL_OP(uint32_t fail, uint32_t pass) { return 12u << 24 | (fail & 7) << 3 | (pass & 7); }   // 描いた所の型紙の番号をどうするか
constexpr uint32_t SCISSOR_XY(uint32_t x, uint32_t y) { return 27u << 24 | (x & 2047) << 11 | (y & 2047); }
constexpr uint32_t SCISSOR_SIZE(uint32_t w, uint32_t h) { return 28u << 24 | (w & 4095) << 12 | (h & 4095); }
constexpr uint32_t BEGIN(uint32_t p) { return 31u << 24 | (p & 15); }
constexpr uint32_t END() { return 33u << 24; }
constexpr uint32_t CLEAR_ALL() { return 38u << 24 | 7; }
constexpr uint32_t VERTEX2F(int32_t x16, int32_t y16) { return 1u << 30 | ((uint32_t)x16 & 32767) << 15 | ((uint32_t)y16 & 32767); }
}  // namespace eve
