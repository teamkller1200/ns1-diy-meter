// 自動生成: tools/gen_fonts.py
#pragma once
#include <stdint.h>
namespace ns1 {
enum FontId : uint8_t { F_SCALE14, F_LABEL16, F_LABEL18, F_ICON, F_RPM45, F_VAL46, F_VAL36, F_VAL28, F_GEAR, F_SPEED, F_SPORT, F_COUNT };
struct Font { uint32_t addr; uint16_t w, h; int16_t x0, y0; uint8_t cell[96]; uint16_t adv16[96]; };
extern const Font kFonts[F_COUNT];
extern const uint32_t kFontBlobSize;
// 文字盤の画像: 数字一覧とCDI、標準、スポーツ（横の目盛り）。ox, oyは画像の中での文字盤の中心
struct Face { uint32_t addr, w, h; float ox, oy; };
constexpr Face kFace[3] = {{497500, 448, 392, 224.0f, 224.5f}, {673116, 540, 463, 270.0f, 270.0f}, {923136, 800, 14, 0.0f, 0.0f}};
extern const uint8_t kFontBlob[];
// にじみ用の字形。字の並びはF_RPM45以降の字形と同じで、上下左右にkBlurPadだけ広い
struct Blur { uint32_t addr; uint16_t w, h; };
constexpr int kBlurPad = 8;
constexpr Blur kBlur[] = {{298392, 21, 26}, {305492, 21, 27}, {312296, 27, 25}, {339296, 23, 22}, {362068, 33, 42}, {371772, 45, 59}, {400980, 95, 127}};
}
