#include "scene.h"
#include "font_data.h"
#include "mathx.h"
namespace ns1 {
namespace {
using namespace eve;
// ---- 色 ----
constexpr uint32_t BG = 0x030304, INK = 0xF7F7F5, GRAY = 0x9EA2A7, RULE = 0x25272A;      // 背景、白い字と目盛り、小さい字、区切り線
constexpr uint32_t TRACK = 0x34373B, ZONE = 0xB3151F, RED = 0xEE2A33, HOT = 0xFF4A50, AMBER = 0xE8B51F, ORANGE = 0xFF8A1E;  // 弧の地、弧の赤い部分、レッドゾーン、警告の字、信号切れ、レッドの手前
constexpr uint32_t UNLIT = 0x3E4044, UNLIT_RED = 0x450F13;   // 標準の、針より先の暗い側（白い所と赤い所）。実物の液晶で見て、ここだけ変える
constexpr float FLASH_DIM = 0.24f;                    // 標準のレッドのタコの点滅で、暗い側に残す明るさ
constexpr uint32_t NEEDLE = 0xFFFFFF, HUB_EDGE = 0x141416, HUB[6] = {0x060607, 0x070708, 0x070708, 0x080809, 0x080809, 0x09090A};
constexpr uint32_t LAMP_ON[3] = {0x2FBF5B, 0xE8B51F, 0xFF3B2E}, LAMP_OFF[3] = {0x0E2C17, 0x372C0B, 0x350D0B};
// ---- 位置。draw_sceneの最初に決める ----
bool BIG = false;                                      // 標準: 文字盤を画面の下まではみ出す大きさに
// スポーツは回転数で背景の色が変わる。その色の上で読める字の色を、draw_sceneの最初に決める
bool INV = false;                                      // 背景に色が付いている間
struct Theme { uint32_t bg, ink, sub, track, zone, alarm; };   // 背景、字、小さい字、棒の地、棒の赤い部分、棒の警告
constexpr Theme T_BLACK = {BG, INK, GRAY, TRACK, ZONE, 0xFF2A1E}, T_ORANGE = {0xFF8200, 0x050506, 0x2B1600, 0xB35A00, 0xB3101A, 0xB3101A},
                T_RED = {0xC4121C, INK, 0xFFDEDA, 0x4A070B, BG, BG};
Theme T = T_BLACK;
float CX = 232, CY = 238.5f;                           // 文字盤の中心
constexpr float RX = 492, RW = 278;                // 数字一覧とCDIの右側の列

int q(float v) { return roundi(v * 16); }

struct Pen {
  DisplayList& d;
  uint32_t prim = 0, color = 0xFFFFFFFF, lw = 0, ps = 0, al = 255;
  int handle = -1, used = 0, face = -1;
  bool twice = false;                               // ビットマップを2倍に引き伸ばしている間
  int8_t slot[F_COUNT], bslot[F_COUNT];             // 字形ごとの登録番号。使った順に0から
  explicit Pen(DisplayList& dl) : d(dl) { for (int8_t& s : slot) s = -1; for (int8_t& s : bslot) s = -1; }
  void begin(uint32_t p) { if (prim != p) { d.add(BEGIN(p)); prim = p; } }
  void rebegin(uint32_t p) { d.add(BEGIN(p)); prim = p; }
  void col(uint32_t c) { if (color != c) { d.add(COLOR(c)); color = c; } }
  void alpha(float a) { const uint32_t n = (uint32_t)roundi(a * 255); if (n != al) { d.add(COLOR_A(n)); al = n; } }   // これから描く物の濃さ
  void v(float x, float y) { d.add(VERTEX2F(q(x), q(y))); }
  void width(float half) { const uint32_t w = (uint32_t)q(half); if (w != lw) { d.add(LINE_WIDTH(w)); lw = w; } }
  void line(float x0, float y0, float x1, float y1, float half, uint32_t c) {
    col(c); width(half); begin(LINES); v(x0, y0); v(x1, y1);
  }
  void disc(float x, float y, float r, uint32_t c) {
    col(c);
    const uint32_t s = (uint32_t)q(r);
    if (s != ps) { d.add(POINT_SIZE(s)); ps = s; }
    begin(POINTS); v(x, y);
  }
  // 角の立った四角。FT81xはLINE_WIDTHの分だけ外に膨らむので、最小の0.5にして内側に寄せて渡す
  void rect(float x, float y, float w, float h, uint32_t c) {
    const float r = 0.5f;
    col(c); width(r); begin(RECTS);
    v(x + r - 0.5f, y + r - 0.5f); v(x + w - r - 0.5f, y + h - r - 0.5f);
  }
  float text_w(FontId f, const char* s) {
    int w = 0;
    for (; *s; s++) w += kFonts[f].adv16[(uint8_t)*s - 32];
    return (float)w / 16;
  }
  void scale(bool on) {
    if (twice == on) return;
    d.add(TRANSFORM_A(on ? 128 : 256)); d.add(TRANSFORM_E(on ? 128 : 256));
    twice = on;
  }
  // align: 0=左 1=中央 2=右。yはベースライン
  void text(FontId f, float x, float y, const char* s, int align, uint32_t c) {
    if (c == INK) glyphs(f, x, y, s, align, c, true);
    glyphs(f, x, y, s, align, c, false);
  }
  // soft: 字のまわりのにじみだけを描く
  void glyphs(FontId f, float x, float y, const char* s, int align, uint32_t c, bool soft) {
    if (align) x -= text_w(f, s) * (align == 1 ? 0.5f : 1.0f);
    if (soft && f < F_RPM45) return;
    const Font& F = kFonts[f];
    int8_t& sl = soft ? bslot[f] : slot[f];
    const bool fresh = sl < 0;                       // その画面で初めて使う字だけ登録する
    if (fresh) sl = (int8_t)used++;
    col(c); scale(soft);
    if (handle != sl) { d.add(BITMAP_HANDLE((uint32_t)sl)); handle = sl; }
    if (fresh && soft) {
      const Blur& B = kBlur[f - F_RPM45];
      d.add(BITMAP_SOURCE(B.addr)); d.add(BITMAP_LAYOUT(FMT_L8, B.w, B.h)); d.add(BITMAP_SIZE_SMOOTH(B.w * 2u, B.h * 2u));
    } else if (fresh) {
      d.add(BITMAP_SOURCE(F.addr)); d.add(BITMAP_LAYOUT(FMT_L4, F.w / 2, F.h)); d.add(BITMAP_SIZE(F.w, F.h));
    }
    begin(BITMAPS);
    const int pad = soft ? kBlurPad : 0;
    int px = q(x);
    for (; *s; s++) {
      const int i = (uint8_t)*s - 32;
      if (F.cell[i] != 255) {
        d.add(CELL(F.cell[i]));
        d.add(VERTEX2F(((px + 8) / 16 + F.x0 - pad) * 16, (roundi(y) + F.y0 - pad) * 16));   // 字は整数の位置に置く
      }
      px += F.adv16[i];
    }
  }
  // 文字盤の画像
  void face_image(const Face& f, uint32_t c = INK) {
    col(c); scale(false);
    if (face >= 0) { d.add(BITMAP_HANDLE((uint32_t)face)); handle = face; begin(BITMAPS); d.add(CELL(0)); v(CX - f.ox, CY - f.oy); return; }   // 2回目は登録済み
    d.add(BITMAP_HANDLE((uint32_t)used)); handle = face = used++;
    d.add(BITMAP_SOURCE(f.addr)); d.add(BITMAP_LAYOUT(FMT_L8, f.w, f.h)); d.add(BITMAP_SIZE(f.w, f.h));
    if (f.w > 511) d.add(BITMAP_SIZE_H(f.w, f.h));
    begin(BITMAPS); d.add(CELL(0)); v(CX - f.ox, CY - f.oy);
  }
};

// ---- 数字を文字に ----
char* put(char* p, int v, int min_digits = 1) {
  char t[12]; int n = 0;
  if (v < 0) { *p++ = '-'; v = -v; }
  do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v || n < min_digits);
  while (n) *p++ = t[--n];
  *p = 0;
  return p;
}
void fmt_x10(char* s, int v) { s = put(s, v / 10); *s++ = '.'; put(s, v % 10); }
void fmt_hm(char* s, int m, int hd) { s = put(s, m / 60, hd); *s++ = ':'; put(s, m % 60, 2); }

// 文字盤とスポーツの帯は、kKneeまでを30度に詰め、残りの240度を上に使う（1000回転の幅は、下が7.5度、4000で22度、13000で31度）。
// 式はtools/gen_fonts.pyのangleと同じにする
constexpr float kKnee = 4000, kKneeDeg = 30, kSpread = 1.0f / 6;
float rpm_deg(const View& v, float rpm) {
  const float u = (rpm - kKnee) / (v.scale_max - kKnee);
  const float deg = u < 0 ? kKneeDeg * rpm / kKnee : kKneeDeg + (270 - kKneeDeg) * ((1 - kSpread) * u + kSpread * u * u);
  return deg;
}
float rpm_angle(const View& v, float rpm) { return (225.0f - rpm_deg(v, rpm)) * (kPi / 180); }

// ---- 丸いタコ ----
void arc(Pen& p, float r, float half, float a0, float a1, uint32_t c, int seg) {
  p.col(c); p.width(half); p.rebegin(LINE_STRIP);
  for (int i = 0; i <= seg; i++) {
    const float a = a0 + (a1 - a0) * (float)i / (float)seg;
    p.v(CX + r * cosx(a), CY - r * sinx(a));
  }
  p.prim = 0;                                      // 次のLINE_STRIPとつながらないように
}
void tach(Pen& p, const View& v) {
  const float a1 = rpm_angle(v, v.scale_max), ar = rpm_angle(v, v.redline), r0 = BIG ? 254.5f : 209.0f, r1 = BIG ? 262.0f : 215.0f;
  for (float rpm = v.redline - 450; rpm < v.redline; rpm += 50) {   // レッドの手前500回転は赤い目盛り
    const float a = rpm_angle(v, rpm), c = cosx(a), s = sinx(a);
    p.line(CX + r0 * c, CY - r0 * s, CX + r1 * c, CY - r1 * s, 0.8f, RED);
  }
  arc(p, r1 - 1.6f, 1.7f, ar, a1, RED, 24);
  p.face_image(kFace[BIG]);                        // 白い目盛りと数字、そのにじみ
}
// 標準の文字盤: 0から針までの数字と目盛りだけが光る。光った文字盤を描いてから、針より先を背景の色で塗りつぶし、
// 同じ形を暗いグレーで置き直す。境目は針の角度で決まり、目盛り1本分（約2度）でなめらかに替わる
uint32_t mix(uint32_t a, uint32_t b, float t) {
  uint32_t c = 0;
  for (int i = 0; i < 24; i += 8) { const float x = (float)(a >> i & 255), y = (float)(b >> i & 255); c |= (uint32_t)roundi(x + (y - x) * t) << i; }
  return c;
}
void unlit(Pen& p, const View& v) {
  constexpr float deg = kPi / 180, half = 5.5f, r1 = 266, r0 = 146, w = half / r1, wide = 9, soft = 2.1f * deg;
  const float k = v.open.on ? v.open.dim : 1;
  // 針が0より下で休んでいる時は、「0」の字も暗い側に入れる
  const float at = rpm_angle(v, v.needle_rpm) + (v.needle_rpm < 0 ? v.needle_rpm * -0.027f * deg : 0), last = rpm_angle(v, v.scale_max) - 14 * deg;
  auto ray = [&](float a, float half) { const float c = cosx(a), s = sinx(a); p.line(CX + r0 * c, CY - r0 * s, CX + r1 * c, CY - r1 * s, half, BG); };
  for (int i = 0; i < 3; i++) { p.alpha(i == 0 ? 0.25f : i == 1 ? 0.33f : 0.5f); ray(at - w - soft * (float)i / 3, half); }   // 白から暗いグレーまで3段で落とす
  p.alpha(1);
  // 塗りつぶした所を型紙に覚えておき、そこだけに置き直す。にじみは薄いので、濃さで切り分けて捨てる
  p.d.add(STENCIL_FUNC(ALWAYS, 1, 255)); p.d.add(STENCIL_OP(KEEP, REPLACE)); p.d.add(ALPHA_FUNC(GEQUAL, 128));
  for (float a = at - soft - wide / r1; a > last; a -= 3.2f * deg) ray(a, wide);
  p.d.add(STENCIL_FUNC(EQUAL, 1, 255)); p.d.add(STENCIL_OP(KEEP, KEEP)); p.d.add(ALPHA_FUNC(GEQUAL, 100));
  if (k > 0.004f) p.face_image(kFace[1], mix(BG, UNLIT, k));
  p.d.add(STENCIL_FUNC(ALWAYS, 0, 255)); p.d.add(ALPHA_FUNC(ALWAYS, 0));
  // 赤い目盛りと弧の、針より先
  const uint32_t red = mix(BG, UNLIT_RED, k);
  for (float rpm = v.redline - 450; rpm < v.redline; rpm += 50) {
    const float a = rpm_angle(v, rpm), c = cosx(a), s = sinx(a);
    if (a < at) p.line(CX + 254.5f * c, CY - 254.5f * s, CX + 262 * c, CY - 262 * s, 0.8f, mix(RED, red, minf(1, (at - a) / soft)));
  }
  const float from = minf(rpm_angle(v, v.redline), at), to = rpm_angle(v, v.scale_max);
  if (from > to) arc(p, 260.4f, 1.7f, from, to, red, 24);
}
// タコの右に沿う細い弧の副計器。下が小さく上が大きい
void side_arc(Pen& p, float lo, float hi, float fill, float red, bool alarm, bool ok, const char* const lab[3]) {
  const float r = BIG ? 290.0f : 243.0f, half = BIG ? 3.2f : 2.0f, k = kPi / 180;
  auto at = [&](float f) { return (lo + (hi - lo) * f) * k; };
  const float f = ok && fill > 0.01f ? fill : 0;
  if (f > 0) {
    // にじみは、外ほど暗い弧を重ねる（背景が黒なので透かさなくてよい。透かすと継ぎ目が二重に濃くなる）
    static const uint32_t halo[3] = {0x070707, 0x0F0F0F, 0x1D1D1D};
    if (!alarm) for (int i = 0; i < 3; i++) arc(p, r, half + 5.0f - 1.7f * (float)i, at(0), at(f), halo[i], 10);
    const int n = BIG ? 5 : 3;                    // 細い弧を並べて太さを出す。端が丸くならない
    for (int i = 0; i < n; i++) arc(p, r + 1.25f * ((float)i - (float)(n - 1) / 2), 0.8f, at(0), at(f), alarm ? 0xFF2A1E : INK, 10);
  }
  if (f < 1) arc(p, r, half * 0.45f, at(f), at(1), TRACK, 12);
  if (f < 1) arc(p, r, half * 0.45f, at(maxf(red, f)), at(1), ZONE, 5);
  for (int i = 0; i <= 8; i++) {
    const float a = at((float)i / 8), c = cosx(a), s = sinx(a), r0 = r + half + 1.5f, r1 = r0 + (i % 4 ? 3.5f : 7.0f);
    p.line(CX + r0 * c, CY - r0 * s, CX + r1 * c, CY - r1 * s, i % 4 ? 0.7f : 1.2f, GRAY);
    const float rl = BIG ? 319.0f : 268.0f;
    if (i % 4 == 0) p.text(F_SCALE14, CX + rl * c, CY - rl * s + 5, lab[i / 4], 1, GRAY);
  }
}
void side_arcs(Pen& p, const View& v) {
  static const char* const wl[3] = {"40", "80", "120"}, * const bl[3] = {"8", "12", "16"};
  const float a0 = BIG ? 6.0f : 7.0f, a1 = BIG ? 35.0f : 50.0f;
  side_arc(p, a0, a1, v.water_bar, v.water_red, v.water_hot, v.water_ok, wl);
  side_arc(p, -a1, -a0, v.volt_bar, v.volt_red, v.volt_bad, v.volt_ok, bl);
}
// 標準のレッドで、タコの点滅が暗い側
bool tach_dim(const View& v) { return BIG && v.zone == 2 && !v.zone_on; }
// 黒い軸の上から、まっすぐ伸びる白い針
void needle(Pen& p, const View& v) {
  const float a = rpm_angle(v, v.needle_rpm), c = cosx(a), s = -sinx(a);
  const float k = v.open.on ? v.open.needle : 1, dim = tach_dim(v) ? FLASH_DIM : 1;
  const uint32_t ink = mix(BG, NEEDLE, dim);
  p.alpha(k);
  p.disc(CX, CY, 30, mix(BG, HUB_EDGE, dim));
  for (int i = 0; i < 6; i++) p.disc(CX, CY, 29.0f - 4.4f * (float)i, mix(BG, HUB[i], dim));
  static const uint8_t al[4] = {6, 10, 16, 25};  // にじみ。太くて薄い線を重ねる
  const float tip = BIG ? 256.0f : 210.0f, hw = 2.0f * (BIG ? 1.2f : 1.0f);
  for (int i = 0; i < 4; i++) {
    p.alpha((float)al[i] / 255 * k);
    p.line(CX + tip * c, CY + tip * s, CX + 3 * c, CY + 3 * s, 8.0f - 1.6f * (float)i, ink);
  }
  p.alpha(k);
  for (int i = -2; i <= 2; i++) {
    const float o = hw * (float)i / 2;
    p.line(CX + tip * c - o * 0.5f * s, CY + tip * s + o * 0.5f * c, CX + 3 * c - o * s, CY + 3 * s + o * c, 0.9f, ink);
  }
}
// 回転数は針だけで読む。数字は出さず、信号切れの時だけ知らせる
void tach_note(Pen& p, const View& v) {
  if (v.signal == Signal::Lost || v.signal == Signal::Unstable) p.text(F_VAL28, CX, CY + (BIG ? 84.0f : 121.0f), "NO SIGNAL", 1, AMBER);
  else if (!BIG) p.text(F_LABEL18, CX, CY + 121, "x1000 r/min", 1, GRAY);
}

// 0-100を計り終えてから10秒だけ出す結果
void run_result(Pen& p, const View& v, float xr, float y) {
    char s[16];
    p.text(F_VAL28, xr, y - 6, v.run_best ? "0-100 BEST" : "0-100", 2, v.run_best ? (INV ? T.ink : LAMP_ON[0]) : T.sub);
    const int c = (int)((v.run_ms100 + 5) / 10);                  // 1/100秒まで
    char* e = put(s, c / 100); *e++ = '.'; put(e, c % 100, 2);
    p.text(F_RPM45, xr - 20, y + 40, s, 2, T.ink);
    p.text(F_VAL28, xr, y + 40, "s", 2, T.sub);
}
// オドとトリップ。文字盤の中、軸の下
void distance(Pen& p, const View& v, float xl, float xr, float y) {
  char s[16];
  p.text(F_LABEL16, xl, y, "ODO", 0, T.sub);
  put(s, (int)(v.odo_100m / 10));
  p.text(F_VAL28, xr, y, s, 2, T.ink);
  p.text(F_LABEL16, xl, y + 36, v.trip_b ? "TRIP B" : "TRIP A", 0, T.sub);
  fmt_x10(s, (int)v.trip_100m);
  p.text(F_VAL28, xr, y + 36, s, 2, T.ink);
}

// ---- 右側 ----
void lamps(Pen& p, const View& v, float x, float w, float gap, float y, float h) {
  const uint32_t* on = LAMP_ON, * off = LAMP_OFF;
  for (int i = 0; i < kLamps; i++) {
    const int k = i < v.lamp_yellow ? 0 : i < v.lamp_red ? 1 : 2;
    p.rect(x + (w + gap) * (float)i, y, w, h, i < v.lamps && i >= v.open.lamp_from && !v.lamps_flash_off ? on[k] : off[k]);
  }
}
// CDIの異常の短い名前。重いものから順に見て、最初に当たったもの
const char* cdi_fault(uint16_t f) {
  static const struct { uint16_t bit; const char* name; } k[] = {
      {0x080, "HV OVER"}, {0x400, "SCR STUCK"}, {0x001, "SIGNAL CUT"}, {0x010, "LOW BATT"}, {0x008, "CURVE DATA"}, {0x004, "SAVE DATA"},
      {0x040, "CPU LATE"}, {0x002, "PU NOISE"}, {0x200, "NO D7"}, {0x100, "STOP INPUT"}, {0x020, "RESTARTED"}};
  for (const auto& e : k) if (f & e.bit) return e.name;
  return f ? "UNKNOWN" : "NONE";
}
// ---- 車体と点火のランプ。消えている間は何も描かない ----
constexpr uint32_t L_GREEN = 0x2FDF6B, L_BLUE = 0x4A90FF, L_AMBER = 0xFFB400, L_RED = 0xFF3B2E;
// オレンジの上では全部、赤の上では赤と青が埋もれるので、形に沿って黒く縁取る（同じ形を黒で12方向に2ドットずらして下に敷く）
void outline(Pen& p, FontId f, float x, float y, const char* c, int align, uint32_t col, int k) {
  if (T.bg != T_ORANGE.bg && !(T.bg == T_RED.bg && (col == L_RED || col == L_BLUE))) return;
  for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++)
    if (i * i + j * j >= 4 && i * i + j * j <= 5) p.text(f, x + (float)(i * k), y + (float)(j * k), c, align, BG);
}
void icon(Pen& p, bool on, const char* c, float x, float y, uint32_t col) {   // (x, y)は中心
  if (!on) return;
  outline(p, F_ICON, x - 22, y + 22, c, 0, col, 1);
  p.text(F_ICON, x - 22, y + 22, c, 0, col);
}
// ニュートラル、点火、オイル、給油を1列に。スポーツのニュートラルは、ギアの所に大きく出す
void telltales(Pen& p, const View& v, float x, float y, float step) {
  icon(p, v.neutral && v.layout != Layout::Sport, "N", x, y, L_GREEN);
  icon(p, v.ign && !v.ign_off, "P", x + step * 1, y, v.ign == 2 ? L_RED : L_AMBER);
  icon(p, v.oil, "O", x + step * 2, y, L_RED);
  icon(p, v.fuel, "F", x + step * 3, y, L_AMBER);
}
// 水温と電圧。値は横の弧の赤さと位置で読む
void heat_volt(Pen& p, const View& v, float x, float y, float step) {
  icon(p, v.water_lamp, "W", x, y, L_RED);
  icon(p, v.volt_lamp, "V", x + step, y, L_RED);
}
void lights(Pen& p, const View& v, float xl, float xr, float xb, float y) {
  icon(p, v.turn_l, "<", xl, y, L_GREEN);
  icon(p, v.turn_r, ">", xr, y, L_GREEN);
  icon(p, v.beam, "B", xb, y, L_BLUE);
}
// 走行中はギアだけ。止まったら、給油までの距離と、トリップの平均速度と時間に替わる
void gear_or_trip(Pen& p, const View& v, float xl, float xr) {
  char s[16];
  if (v.speed < 0) return;                         // 速度のセンサーがない
  if (!v.stopped) {
    p.text(F_LABEL16, xl, 366, "GEAR", 0, GRAY);
    s[0] = v.gear ? (char)('0' + v.gear) : '-'; s[1] = 0;
    p.text(F_GEAR, xr, 366, s, 2, v.gear ? INK : GRAY);
    return;
  }
  auto row = [&](float y, const char* name) { p.text(F_LABEL16, xl, y, name, 0, GRAY); p.text(F_VAL28, xr, y, s, 2, INK); };
  put(s, v.range_km); row(312, "RANGE");
  if (v.avg_kmh) put(s, v.avg_kmh); else { s[0] = s[1] = '-'; s[2] = 0; }
  row(344, "AVG");
  fmt_hm(s, v.trip_min, 1); row(376, "TIME");
}
// 数字一覧: 数字を全部出す
void classic(Pen& p, const View& v) {
  char s[16];
  lamps(p, v, RX, 12, 2, 28, 8.0f);     // 20個×12 + 19すき間×2 = 278
  const float hl = RX, hr = RX + RW, vl = 546.0f;   // 弧の副計器の分だけ見出しを右へ
  side_arcs(p, v);
  p.text(F_LABEL16, hl, 58.0f, "SHIFT", 0, GRAY);

  p.text(F_LABEL16, vl, 129.0f, "WATER (\x7f" "C)", 0, v.water_hot ? HOT : GRAY);
  if (v.water_ok) put(s, v.water_c); else { s[0] = s[1] = '-'; s[2] = 0; }
  p.text(F_VAL46, hr, 146.0f, s, 2, v.water_hot ? HOT : v.water_ok ? INK : GRAY);

  p.text(F_LABEL16, vl, 257.0f, "BATTERY (V)", 0, v.volt_bad ? HOT : GRAY);
  if (v.volt_ok) fmt_x10(s, v.volt_x10); else { s[0] = s[1] = '-'; s[2] = 0; }
  p.text(F_VAL46, hr, 274.0f, s, 2, v.volt_bad ? HOT : v.volt_ok ? INK : GRAY);

  p.line(RX, 324, RX + RW - 1, 324, 0.5f, RULE);
  const float c2 = 657;
  p.text(F_LABEL16, hl, 350, "PEAK rpm", 0, GRAY);
  if (v.peak_rpm) put(s, v.peak_rpm); else { s[0] = s[1] = '-'; s[2] = 0; }
  p.text(F_VAL36, hl, 390, s, 0, INK);
  p.text(F_LABEL16, c2, 350, "CLOCK", 0, GRAY);
  if (v.clock_min >= 0) { fmt_hm(s, v.clock_min, 1); p.text(F_VAL36, c2, 390, s, 0, INK); }
  else p.text(F_VAL36, c2, 390, "--:--", 0, GRAY);
  p.text(F_LABEL16, hl, 417, "RUN TIME", 0, GRAY);
  fmt_hm(s, v.run_min, 1);
  p.text(F_VAL28, hl, 450, s, 0, INK);
  p.text(F_LABEL16, c2, 417, "AIR TEMP", 0, GRAY);
  if (v.air_ok) { char* e = put(s, v.air_c); e[0] = ' '; e[1] = 0x7F; e[2] = 'C'; e[3] = 0; p.text(F_VAL28, c2, 450, s, 0, INK); }
  else p.text(F_VAL28, c2, 450, "--", 0, GRAY);
}
// CDIの情報: 左は数字一覧と同じタコ、右に点火の様子。届いていない間は「--」
void cdi_info(Pen& p, const View& v) {
  char s[16];
  const CdiInfo& c = v.cdi;
  const uint32_t ink = c.live ? INK : GRAY;
  const float hl = RX, hr = RX + RW, vl = 546, c2 = 657;
  auto num = [&](FontId f, float x, float y, int64_t n, int align, bool tenth) {
    if (!c.live) { s[0] = s[1] = '-'; s[2] = 0; } else if (tenth) fmt_x10(s, (int)(n < 0 ? 0 : n)); else put(s, (int)n);
    p.text(f, x, y, s, align, ink);
  };
  lamps(p, v, RX, 12, 2, 28, 8);
  side_arcs(p, v);
  p.text(F_LABEL16, vl, 100, "IGNITION BTDC", 0, GRAY);
  num(F_VAL46, hr - 16, 142, c.adv10, 2, true);
  if (c.live) p.text(F_VAL36, hr, 136, "\x7f", 2, GRAY);
  p.text(F_LABEL16, vl, 192, "CURVE", 0, GRAY);
  s[0] = (char)('A' + c.slot); s[1] = 0;
  p.text(F_VAL36, hr, 198, c.live ? s : "--", 2, ink);
  p.text(F_LABEL16, vl, 236, "CDI", 0, GRAY);
  static const char* const st[5] = {"STOP", "SYNC", "START", "RUN", "NO PICKUP"};
  p.text(F_VAL28, hr, 240, !c.live ? "NO LINK" : st[c.state < 5 ? c.state : 0], 2, !c.live || c.state == 4 ? AMBER : INK);
  p.text(F_LABEL16, vl, 280, "FAULT", 0, GRAY);
  p.text(F_VAL28, hr, 284, c.live ? cdi_fault(c.fault) : "--", 2, c.live && c.fault ? HOT : c.live ? INK : GRAY);
  p.line(RX, 324, RX + RW - 1, 324, 0.5f, RULE);
  p.text(F_LABEL16, hl, 350, "CAPACITOR (V)", 0, GRAY);
  num(F_VAL36, hl, 390, c.cap_v, 0, false);
  p.text(F_LABEL16, c2, 350, "BATTERY (V)", 0, GRAY);
  num(F_VAL36, c2, 390, (c.bat_mv + 50) / 100, 0, true);
  p.text(F_LABEL16, hl, 417, "MISSED PULSES", 0, GRAY);
  num(F_VAL28, hl, 450, c.miss, 0, false);
  p.text(F_LABEL16, c2, 417, "NOISE", 0, GRAY);
  num(F_VAL28, c2, 450, c.noise, 0, false);
}
// 標準のランプ。オープニングの間もはっきり出す
void ride_lamps(Pen& p, const View& v) {
  p.alpha(1);
  telltales(p, v, 638, 411, 44);
  heat_volt(p, v, 626, 42, 48);
  lights(p, v, 30, 770, 722, 42);
}
// 標準: 左に大きいタコ、右に速度。水温と電圧は弧だけで、数字は警告の時だけ出す
void ride(Pen& p, const View& v) {
  char s[16];
  const float hr = 792;
  // 電源を入れた時の動きの間だけ、出てくる順に濃さを変える。0なら描かない
  auto part = [&](float k) { p.alpha(v.open.on ? k : 1); return !v.open.on || k > 0.004f; };
  if (part(v.open.band)) lamps(p, v, 2, 36, 4, 7, 5);
  if (part(v.open.side)) {
    side_arcs(p, v);
    p.text(F_LABEL16, 552, 110, "WATER", 0, v.water_hot ? HOT : GRAY);
    p.text(F_LABEL16, 545, 475, "VOLT", 0, v.volt_bad ? HOT : GRAY);
  }
  if (part(v.open.speed)) {
    if (v.speed >= 0) put(s, v.speed); else { s[0] = s[1] = '-'; s[2] = 0; }
    p.text(F_SPEED, hr, 238, s, 2, v.speed >= 0 ? INK : GRAY);
    p.text(F_VAL28, hr, 276, "km/h", 2, GRAY);
    if (v.run_show) run_result(p, v, hr, 326); else gear_or_trip(p, v, 640, hr);
  }
  if (part(v.open.dist)) distance(p, v, CX - 76, CX + 76, CY + 128);
  if (part(v.open.dist)) {
    if (v.clock_min >= 0) fmt_hm(s, v.clock_min, 1);
    p.text(F_RPM45, hr, 473, v.clock_min >= 0 ? s : "--:--", 2, v.clock_min >= 0 ? INK : GRAY);
  }
}
// ---- スポーツ: 横幅いっぱいのタコと大きいギア。背景は11500からオレンジ、レッドゾーンで赤の点滅 ----
float rpm_x(const View& v, float rpm) { return 2 + 796 * rpm_deg(v, clampf(rpm, 0, v.scale_max)) / 270; }
void sport_tach(Pen& p, const View& v) {
  constexpr float Y = 57, H = 80;                      // 帯。上に線と数字、下に線
  constexpr uint32_t FILL = 0xB2B4B8, MASK = 0x26282A, MASK_RED = 0x3A1013, TIP = 0xFF1F2B;
  const float xr = rpm_x(v, v.redline), xo = rpm_x(v, v.redline - 500), x = rpm_x(v, v.needle_rpm);
  if (INV) p.rect(0, Y - 2, 800, H + 4, BG);           // 帯は黒の上に残す。シフト表示の帯はスポーツでは出さない
  p.rect(2, Y, xr - 2, H, MASK);
  p.rect(xr, Y, 798 - xr, H, MASK_RED);
  const bool on = v.needle_rpm > 0;
  if (on && x > 3) p.rect(2, Y, x - 2, H, FILL);
  for (float r = 1000; r < v.scale_max; r += r < 4000 ? 1000.0f : 500.0f) {    // 1000回転ごとに太く、4000から上は500でも細く切る
    const float w = (int)r % 1000 ? 1.0f : 3.0f;
    p.rect((float)roundi(rpm_x(v, r) - w / 2), Y, w, H, BG);
  }
  if (on) {
    p.d.add(COLOR_A(60)); p.rect(x - 5, Y - 2, 10, H + 4, TIP); p.d.add(COLOR_A(255));
    p.rect(maxf(x - 3, 2), Y - 2, 5, H + 4, TIP);      // 針の代わり
  }
  if (v.signal == Signal::Lost || v.signal == Signal::Unstable) p.text(F_VAL28, 400, Y + 50, "NO SIGNAL", 1, AMBER);
  // 上下の線と目盛り。1枚の絵を、白、オレンジ、赤に塗り分ける
  const float edge[4] = {0, xo, xr, 800};
  const uint32_t c[3] = {T.ink, INV ? T.ink : ORANGE, INV ? T.ink : RED};
  p.scale(false);
  p.d.add(BITMAP_HANDLE((uint32_t)p.used)); p.handle = p.used++;
  p.d.add(BITMAP_SOURCE(kFace[2].addr)); p.d.add(BITMAP_LAYOUT(FMT_L8, kFace[2].w, kFace[2].h));
  p.d.add(BITMAP_SIZE(kFace[2].w, kFace[2].h)); p.d.add(BITMAP_SIZE_H(kFace[2].w, kFace[2].h));
  p.begin(BITMAPS);
  for (int i = 0; i < 3; i++) {
    const int a = roundi(edge[i]), b = roundi(edge[i + 1]);
    p.d.add(SCISSOR_XY((uint32_t)a, 0)); p.d.add(SCISSOR_SIZE((uint32_t)(b - a), 480)); p.col(c[i]);
    p.d.add(CELL(0)); p.v(0, Y - 13); p.d.add(CELL(1)); p.v(0, Y + H);
  }
  p.d.add(SCISSOR_XY(0, 0)); p.d.add(SCISSOR_SIZE(800, 480));
  for (int i = 0; i * 1000 <= (int)v.scale_max; i++) {
    if (i == 1 || i == 3) continue;                    // 詰めた所は0、2、4だけ
    char s[4]; put(s, i);
    const float w = p.text_w(F_RPM45, s), at = clampf(rpm_x(v, (float)i * 1000) - w / 2, 2, 798 - w);
    p.text(F_RPM45, at, 42, s, 0, !INV && (float)i * 1000 >= v.redline ? HOT : T.ink);
  }
}
// 水温と電圧。標準の弧をまっすぐにしたもの
void side_bar(Pen& p, float x, float y, float w, const char* name, float fill, float red, bool alarm, bool ok, const char* const lab[3]) {
  const float f = ok ? fill : 0;
  const uint32_t sub = T.sub;
  p.text(F_LABEL16, x, y - 14, name, 0, alarm && !INV ? HOT : sub);
  p.rect(x, y, w, 3, T.track);
  p.rect(x + w * red, y, w * (1 - red), 3, T.zone);
  if (f > 0.01f) p.rect(x, y - 2, w * f, 7, alarm ? T.alarm : T.ink);
  for (int i = 0; i <= 8; i++) p.rect(x + (w - 2) * (float)i / 8, y + 8, i % 4 ? 1.0f : 2.0f, i % 4 ? 4.0f : 7.0f, sub);
  for (int i = 0; i < 3; i++) p.text(F_SCALE14, x + w * (float)i / 2, y + 30, lab[i], i, sub);
}
void sport(Pen& p, const View& v) {
  char s[16];
  const float hr = 792, hl = 14;
  const uint32_t sub = T.sub;
  sport_tach(p, v);
  if (v.neutral) { outline(p, F_SPORT, 400, 442, "N", 1, L_GREEN, 2); p.text(F_SPORT, 400, 442, "N", 1, L_GREEN); }
  else { s[0] = v.gear && !v.stopped ? (char)('0' + v.gear) : '-'; s[1] = 0; p.text(F_SPORT, 400, 442, s, 1, s[0] == '-' ? sub : T.ink); }
  if (v.speed >= 0) put(s, v.speed); else { s[0] = s[1] = '-'; s[2] = 0; }
  p.text(F_SPEED, hr, 330, s, 2, v.speed >= 0 ? T.ink : sub);
  p.text(F_VAL28, hr, 368, "km/h", 2, sub);
  static const char* const wl[3] = {"40", "80", "120"}, * const bl[3] = {"8", "12", "16"};
  side_bar(p, hl, 246, 220, "WATER", v.water_bar, v.water_red, v.water_hot, v.water_ok, wl);
  side_bar(p, hl, 326, 220, "VOLT", v.volt_bar, v.volt_red, v.volt_bad, v.volt_ok, bl);
  if (v.run_show) run_result(p, v, 234, 433);
  else distance(p, v, hl, 200, 437);
  telltales(p, v, 638, 411, 44);
  heat_volt(p, v, 626, 178, 48);
  lights(p, v, 30, 770, 722, 178);
  if (v.clock_min >= 0) fmt_hm(s, v.clock_min, 1);
  p.text(F_RPM45, hr, 473, v.clock_min >= 0 ? s : "--:--", 2, v.clock_min >= 0 ? T.ink : sub);
}
}  // namespace

void draw_scene(const View& v, DisplayList& d) {
  d.begin();
  // 赤は点滅。消えている側は普段の黒い画面
  T = v.layout != Layout::Sport || !v.zone ? T_BLACK : v.zone == 1 ? T_ORANGE : v.zone_on ? T_RED : T_BLACK;
  INV = T.bg != BG;
  d.add(CLEAR_COLOR(T.bg));
  d.add(CLEAR_ALL());
  BIG = v.layout == Layout::Ride;
  CX = BIG ? 268.0f : 232.0f;
  CY = BIG ? 287.0f : 238.5f;
  Pen p{d};
  if (v.layout == Layout::Sport) { sport(p, v); d.finish(); return; }
  tach(p, v);
  if (BIG) unlit(p, v);
  // レッドの点滅の暗い側。ここまでに描いたのはタコの数字と目盛りと弧だけなので、黒を薄くかぶせるとタコだけが暗くなる
  if (tach_dim(v)) { p.alpha(1 - FLASH_DIM); p.rect(0, 0, 548, 480, BG); p.alpha(1); }
  tach_note(p, v);
  if (BIG) ride(p, v);
  else {
    if (v.layout == Layout::Cdi) cdi_info(p, v); else classic(p, v);
    if (v.run_show) run_result(p, v, 306, 415); else distance(p, v, 158, 306, 415);
    heat_volt(p, v, 556, 68, 40);
    telltales(p, v, 636, 68, 40);
    icon(p, v.turn_l, "<", 30, 450, L_GREEN);
    icon(p, v.turn_r, ">", 452, 450, L_GREEN);
    icon(p, v.beam, "B", 30, 34, L_BLUE);
  }
  needle(p, v);                                  // 針は最後、文字の上を通る
  if (BIG) ride_lamps(p, v);
  d.finish();
}
}  // namespace ns1
