#include "link.h"
namespace ns1 {
uint16_t crc16(const uint8_t* p, int n, uint16_t c) {
  while (n--) { c = (uint16_t)(c ^ *p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); }
  return c;
}
static int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
bool LineIn::feed(uint8_t u) {
  const char c = (char)u;
  if (c == '$') { n_ = 0; skip_ = false; return false; }
  if (c != '\n') { if (n_ < kLineMax - 1) b_[n_++] = c; else skip_ = true; return false; }
  int n = n_;
  n_ = 0;
  if (n && b_[n - 1] == '\r') n--;
  if (skip_ || n < 6 || b_[n - 5] != '*') return false;
  int want = 0;
  for (int i = n - 4; i < n; i++) { const int h = digit(b_[i]); if (h < 0) return false; want = want << 4 | h; }
  n -= 5;
  if (crc16((const uint8_t*)b_, n) != want) return false;
  b_[n] = 0; nf_ = 0; at_[nf_++] = 0;
  for (int i = 0; i < n; i++) if (b_[i] == ',') { b_[i] = 0; if (nf_ < 16) at_[nf_++] = (int16_t)(i + 1); }
  return true;
}
bool LineIn::num(int i, int64_t* out) const {
  const char* s = str(i);
  const bool neg = *s == '-';
  if (neg) s++;
  if (!*s) return false;
  int64_t v = 0; int d = 0;
  for (; *s; s++) { if (*s < '0' || *s > '9' || ++d > 15) return false; v = v * 10 + (*s - '0'); }
  *out = neg ? -v : v;
  return true;
}
bool LineIn::hex(int i, int64_t* out) const {
  const char* s = str(i);
  int64_t v = 0; int d = 0;
  for (; *s; s++) { const int h = digit(*s); if (h < 0 || ++d > 4) return false; v = v << 4 | h; }
  *out = v;
  return d > 0;
}
void LineOut::begin(const char* h) { n_ = 0; put('$'); while (*h) put(*h++); }
void LineOut::add(const char* s) { put(','); while (*s) put(*s++); }
void LineOut::add(int64_t v) {
  char t[24]; int n = 0;
  put(',');
  if (v < 0) { put('-'); v = -v; }
  do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
  while (n) put(t[--n]);
}
int LineOut::end() {
  const uint16_t c = crc16((const uint8_t*)b_ + 1, n_ - 1);
  b_[n_++] = '*';
  for (int s = 12; s >= 0; s -= 4) b_[n_++] = "0123456789ABCDEF"[c >> s & 15];
  b_[n_++] = '\n';
  return n_;
}
}  // namespace ns1
