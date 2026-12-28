// CDIと同じ「$中身*CRC」の行を組み立て・読み取りする。CDI側の決まりは ns1-diy-cdi の software/PROTOCOL.md、メーターの分は docs/メーターの通信.md
#pragma once
#include <stdint.h>
namespace ns1 {
constexpr int kLineMax = 320;
uint16_t crc16(const uint8_t* p, int n, uint16_t c = 0xFFFF);
class LineIn {                      // 1文字ずつ受けて、検査の合った行だけ渡す
 public:
  bool feed(uint8_t c);             // 1行そろって正しければtrue。中身はfieldsで読む
  int count() const { return nf_; }
  const char* str(int i) const { return i < nf_ ? b_ + at_[i] : ""; }
  bool num(int i, int64_t* out) const;   // 数字として読めなければfalse
  bool hex(int i, int64_t* out) const;   // 16進4桁まで
 private:
  char b_[kLineMax];
  int n_ = 0, nf_ = 0;
  bool skip_ = false;
  int16_t at_[24];
};
class LineOut {
 public:
  void begin(const char* head);
  void add(int64_t v);
  void add(int v) { add((int64_t)v); }
  void add(uint32_t v) { add((int64_t)v); }
  void add(const char* s);
  int end();                        // 全体の長さ
  const char* data() const { return b_; }
 private:
  void put(char c) { if (n_ < kLineMax - 8) b_[n_++] = c; }
  char b_[kLineMax];
  int n_ = 0;
};
}  // namespace ns1
