#include "ft81x_raster.h"
namespace {
constexpr int W = 800, H = 480;
struct Bmp { uint32_t src, stride, lh, fmt; int w, h; bool set, smooth; };
struct Ctx {
  uint8_t* px; const uint8_t* ram; uint32_t ram_size;
  int cr = 255, cg = 255, cb = 255, ca = 255, sx0 = 0, sy0 = 0, sx1 = W, sy1 = H;
  int cost[H]; int err = 0;
  int af = 7, ar = 0, sf = 7, sr = 0, sm = 255, sfail = 1, spass = 1;   // ALPHA_FUNC、STENCIL_FUNC、STENCIL_OP
  uint8_t st[W * H];
};
inline bool pass(int f, int v, int ref) { return f == 7 || (f == 1 && v < ref) || (f == 2 && v <= ref) || (f == 3 && v > ref) || (f == 4 && v >= ref) || (f == 5 && v == ref) || (f == 6 && v != ref); }
inline void blend(Ctx& c, int x, int y, int a) {
  uint8_t* p = c.px + (y * W + x) * 4;
  if (c.ca < 255) a = (a > 255 ? 255 : a) * c.ca / 255;
  if (c.af != 7 && !pass(c.af, a > 255 ? 255 : a, c.ar)) return;
  if (c.sf != 7 || c.spass != 1) {
    uint8_t& s = c.st[y * W + x];
    const bool ok = pass(c.sf, s & c.sm, c.sr & c.sm);
    const int o = ok ? c.spass : c.sfail;
    s = (uint8_t)(o == 0 ? 0 : o == 2 ? c.sr : o == 3 ? (s < 255 ? s + 1 : 255) : s);
    if (!ok) return;
  }
  if (a >= 255) { p[0] = (uint8_t)c.cr; p[1] = (uint8_t)c.cg; p[2] = (uint8_t)c.cb; return; }
  p[0] = (uint8_t)(p[0] + (c.cr - p[0]) * a / 255); p[1] = (uint8_t)(p[1] + (c.cg - p[1]) * a / 255); p[2] = (uint8_t)(p[2] + (c.cb - p[2]) * a / 255);
}
inline int cover(float edge) { return edge >= 1 ? 255 : edge <= 0 ? 0 : (int)(edge * 255); }
inline int fl(float v) { const int i = (int)v; return v < (float)i ? i - 1 : i; }
inline float mn(float a, float b) { return a < b ? a : b; }
inline float mx(float a, float b) { return a > b ? a : b; }
// 塗る速さは仕様書のビットマップの値（16px/クロック）を線や円にも当てはめた推定
void charge(Ctx& c, int y, int x0, int x1) { if (x1 > x0) c.cost[y] += (x1 - x0 + 15) / 16; }
void capsule(Ctx& c, float x0, float y0, float x1, float y1, float r) {   // 両端が丸い線。長さ0なら円
  const float dx = x1 - x0, dy = y1 - y0, L2 = dx * dx + dy * dy, R = r + 0.5f, L = __builtin_sqrtf(L2);
  int ya = fl(mn(y0, y1) - R), yb = fl(mx(y0, y1) + R) + 1;
  if (ya < c.sy0) ya = c.sy0;
  if (yb >= c.sy1) yb = c.sy1 - 1;
  for (int y = ya; y <= yb; y++) {
    // この行で線が通る範囲だけを見る
    float a = mn(x0, x1) - R, b = mx(x0, x1) + R;
    if (L2 > 0 && (dy > 0.01f || dy < -0.01f)) {
      const float half = R * L / (dy < 0 ? -dy : dy), xc = x0 + ((float)y - y0) * dx / dy;
      // 端の丸みの分だけ余裕を持たせる
      a = mx(a, xc - half - R); b = mn(b, xc + half + R);
    } else if (L2 == 0) {
      const float d = (float)y - y0, h2 = R * R - d * d;
      if (h2 <= 0) continue;
      const float h = __builtin_sqrtf(h2);
      a = x0 - h; b = x0 + h;
    }
    int xa = fl(a), xb = fl(b) + 2;
    if (xa < c.sx0) xa = c.sx0;
    if (xb > c.sx1) xb = c.sx1;
    int first = -1, last = -1;
    const float in2 = r > 0.5f ? (r - 0.5f) * (r - 0.5f) : 0;
    for (int x = xa; x < xb; x++) {
      const float px = (float)x - x0, py = (float)y - y0;
      float t = L2 > 0 ? (px * dx + py * dy) / L2 : 0;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      const float ex = px - t * dx, ey = py - t * dy, d2 = ex * ex + ey * ey;
      const int cv = d2 <= in2 ? 255 : d2 >= R * R ? 0 : cover(R - __builtin_sqrtf(d2));
      if (cv) { blend(c, x, y, cv); if (first < 0) first = x; last = x; }
    }
    if (first >= 0) charge(c, y, first, last + 1);
  }
}
void rrect(Ctx& c, float x0, float y0, float x1, float y1, float r) {
  if (x1 < x0) { const float t = x0; x0 = x1; x1 = t; }
  if (y1 < y0) { const float t = y0; y0 = y1; y1 = t; }
  const float R = r + 0.5f;
  int ya = fl(y0 - R), yb = fl(y1 + R) + 1, xa = fl(x0 - R), xb = fl(x1 + R) + 2;
  if (ya < c.sy0) ya = c.sy0;
  if (yb >= c.sy1) yb = c.sy1 - 1;
  if (xa < c.sx0) xa = c.sx0;
  if (xb > c.sx1) xb = c.sx1;
  for (int y = ya; y <= yb; y++) {
    const float ey = mx(mx(y0 - (float)y, (float)y - y1), 0);
    for (int x = xa; x < xb; x++) {
      const float ex = mx(mx(x0 - (float)x, (float)x - x1), 0);
      const int cv = cover(R - __builtin_sqrtf(ex * ex + ey * ey));
      if (cv) blend(c, x, y, cv);
    }
    charge(c, y, xa, xb);
  }
}
void bitmap(Ctx& c, const Bmp& b, uint32_t cell, int x0, int y0, int ta, int te) {
  const uint32_t base = b.src + cell * b.stride * b.lh;
  if (!b.set || base + b.stride * b.lh > c.ram_size) { c.err++; return; }
  if (b.fmt == 3) {                                     // L8。拡大して、まわり4点からなめらかに求める
    auto at = [&](int u, int v) { return u < 0 || v < 0 || u >= (int)b.stride || v >= (int)b.lh ? 0 : (int)c.ram[base + (uint32_t)v * b.stride + (uint32_t)u]; };
    for (int j = 0; j < b.h; j++) {
      const int y = y0 + j;
      if (y < c.sy0 || y >= c.sy1) continue;
      const int xa = x0 < 0 ? 0 : x0, xb = x0 + b.w > W ? W : x0 + b.w;
      c.cost[y] += (xb - xa) / (b.smooth ? 4 : 16);
      const int vv = j * te, v = vv >> 8, fv = b.smooth ? vv & 255 : 0;
      for (int i = 0; i < b.w; i++) {
        const int x = x0 + i, uu = i * ta, u = uu >> 8, fu = b.smooth ? uu & 255 : 0;
        if (x < c.sx0 || x >= c.sx1) continue;
        const int a = ((at(u, v) * (256 - fu) + at(u + 1, v) * fu) * (256 - fv) + (at(u, v + 1) * (256 - fu) + at(u + 1, v + 1) * fu) * fv) >> 16;
        if (a) blend(c, x, y, a);
      }
    }
    return;
  }
  if (ta != 256 || te != 256) { c.err++; return; }      // L4は等倍だけ使う
  for (int j = 0; j < b.h; j++) {
    const int y = y0 + j;
    if (y < c.sy0 || y >= c.sy1) continue;
    charge(c, y, x0, x0 + b.w);
    if (j >= (int)b.lh) continue;
    for (int i = 0; i < b.w; i++) {
      const int x = x0 + i;
      if (x < c.sx0 || x >= c.sx1 || i >= (int)b.stride * 2) continue;
      const uint8_t v = c.ram[base + (uint32_t)j * b.stride + (uint32_t)i / 2];
      const int a = (i & 1 ? v & 15 : v >> 4) * 17;
      if (a) blend(c, x, y, a);
    }
  }
}
}  // namespace
RasterStats ft81x_render(const uint32_t* dl, int n, const uint8_t* ram_g, uint32_t ram_size, uint8_t* rgba) {
  static Ctx c; c = Ctx{}; c.px = rgba; c.ram = ram_g; c.ram_size = ram_size;
  static Bmp bm[32];
  for (Bmp& b : bm) b = Bmp();
  uint32_t prim = 0, handle = 0, cell = 0, clr = 0;
  float ps = 1, lw = 1, lx = 0, ly = 0;
  int ta = 256, te = 256;
  int nv = 0, used = 0, sx = 0, sy = 0, sw = W, sh = H;
  bool ended = false;
  auto scissor = [&] {
    c.sx0 = sx < W ? sx : W; c.sy0 = sy < H ? sy : H;
    c.sx1 = sx + sw < W ? sx + sw : W; c.sy1 = sy + sh < H ? sy + sh : H;
  };
  for (int i = 0; i < n && !ended; i++) {
    const uint32_t w = dl[i], op = w >> 24;
    used++;
    if (w >> 30 == 1) {                                 // VERTEX2F（1/16px、符号つき15ビット）
      int xi = (int)(w >> 15 & 32767), yi = (int)(w & 32767);
      if (xi & 16384) xi -= 32768;
      if (yi & 16384) yi -= 32768;
      const float x = (float)xi / 16, y = (float)yi / 16;
      switch (prim) {
        case 1: bitmap(c, bm[handle], cell, fl(x), fl(y), ta, te); break;
        case 2: capsule(c, x, y, x, y, ps); break;
        case 3: if (nv & 1) capsule(c, lx, ly, x, y, lw); break;
        case 4: if (nv) capsule(c, lx, ly, x, y, lw); break;
        case 9: if (nv & 1) rrect(c, lx, ly, x, y, lw); break;
        default: c.err++;
      }
      lx = x; ly = y; nv++;
      continue;
    }
    if (w >> 31) { c.err++; continue; }
    Bmp& b = bm[handle];
    switch (op) {
      case 0: ended = true; break;
      case 1: b.src = w & 0x3FFFFF; break;
      case 2: clr = w & 0xFFFFFF; break;
      case 4: c.cr = (int)(w >> 16 & 255); c.cg = (int)(w >> 8 & 255); c.cb = (int)(w & 255); break;
      case 5: handle = w & 31; break;
      case 6: cell = w & 127; break;
      case 7: b.fmt = w >> 19 & 31; if (b.fmt != 2 && b.fmt != 3) c.err++; b.stride = w >> 9 & 1023; b.lh = w & 511; b.set = true; break;
      case 8: b.smooth = w >> 20 & 1; b.w = (b.w & ~511) | (int)(w >> 9 & 511); b.h = (b.h & ~511) | (int)(w & 511); break;
      case 41: b.w = (b.w & 511) | (int)(w >> 2 & 3) << 9; b.h = (b.h & 511) | (int)(w & 3) << 9; break;
      case 9: c.af = (int)(w >> 8 & 7); c.ar = (int)(w & 255); break;
      case 10: c.sf = (int)(w >> 16 & 7); c.sr = (int)(w >> 8 & 255); c.sm = (int)(w & 255); break;
      case 12: c.sfail = (int)(w >> 3 & 7); c.spass = (int)(w & 7); if ((w & 7) > 3) c.err++; break;
      case 13: ps = (float)(w & 8191) / 16; break;
      case 14: lw = (float)(w & 4095) / 16; break;
      case 16: c.ca = (int)(w & 255); break;
      case 21: ta = (int)(w & 131071); break;
      case 25: te = (int)(w & 131071); break;
      case 27: sx = (int)(w >> 11 & 2047); sy = (int)(w & 2047); scissor(); break;
      case 28: sw = (int)(w >> 12 & 4095); sh = (int)(w & 4095); scissor(); break;
      case 31: prim = w & 15; nv = 0; break;
      case 33: prim = 0; break;
      case 38:
        for (int k = 0; k < W * H; k++) { c.st[k] = 0; rgba[k * 4] = (uint8_t)(clr >> 16); rgba[k * 4 + 1] = (uint8_t)(clr >> 8); rgba[k * 4 + 2] = (uint8_t)clr; rgba[k * 4 + 3] = 255; }
        break;
      default: c.err++;
    }
  }
  if (!ended) c.err++;
  RasterStats s{used, 0, 0, c.err};
  for (int y = 0; y < H; y++) if (c.cost[y] + used > s.max_line_clocks) { s.max_line_clocks = c.cost[y] + used; s.max_line_y = y; }
  return s;
}
