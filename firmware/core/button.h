// ハンドルのボタン1個（あとから付ける。付いていなければ、ずっと「押されていない」）。1回、2回、長押しを見分ける。
// 決めるのは離した時。線が車体に触れて押しっぱなしになっても、何も起こさないため
#pragma once
#include "config.h"
namespace ns1 {
class Button {
 public:
  enum Event : uint8_t { None, Short, Double, Long };
  explicit Button(const Config& c) : c_(c) {}
  void reset() { *this = Button(c_); wait_ms_ = c_.btn_arm_ms; }
  Button& operator=(const Button& o) { s_ = o.s_; wait_ms_ = o.wait_ms_; return *this; }
  bool down() const { return s_.down; }
  bool armed() const { return s_.armed; }     // falseの間は何をしても無視する
  // 画面を描く直前に1回。lowは、線がGNDにつながっている間true
  Event update(uint64_t now, bool low) {
    if (!s_.last || now > s_.last + 200000) { s_.since = s_.leak = now; s_.n = 0; s_.one = false; if (s_.last && s_.down) s_.dirty = true; }   // 見ていなかった間のことは分からない
    s_.last = now;
    while (now >= s_.leak + 500000) { s_.leak += 500000; if (s_.edges) s_.edges--; }
    if (low != s_.raw) {
      s_.raw = low; s_.since = now; s_.n = 0;
      if (s_.down && !low) s_.blip = true;
      if (++s_.edges > c_.btn_edges_max) lock();                       // ばたつき。線か接点がおかしい
    }
    if (s_.n < 255) s_.n++;
    const uint32_t ms = (uint32_t)((now - s_.since) / 1000);
    const bool steady = s_.n >= 4 && ms >= c_.btn_steady_ms;           // 弾みとノイズ。時間と回数の両方で見る
    if (s_.down && (now - s_.at) / 1000 > c_.btn_stuck_ms) lock();     // 押しっぱなし
    if (steady && s_.raw) {
      if (!s_.down) {
        s_.down = true; s_.at = s_.since; s_.blip = s_.dirty = false; s_.calm = s_.edges <= 7;
        const bool soon = s_.up && s_.at < s_.up + (uint64_t)c_.btn_double_ms * 1000;
        s_.second = s_.one; s_.one = false;                            // 1回目の続き。1回目はここで取り下げる
        if (!s_.second && soon) s_.dirty = true;                       // 2回押しのすぐ後の3回目などは、何もしない
      } else if (s_.blip) { s_.blip = false; s_.dirty = true; }        // 押している途中で一度切れた。人の1回とは数えない
      return None;
    }
    if (steady && s_.down) {
      s_.down = false; s_.up = s_.since;
      const uint32_t held = (uint32_t)((s_.since - s_.at) / 1000);
      if (s_.armed && !s_.dirty) {
        if (held <= c_.btn_short_ms) { if (s_.second) return Double; s_.one = true; }
        else if (!s_.second && s_.calm && held >= c_.btn_long_ms && held <= c_.btn_stuck_ms) return Long;   // 短く押してからの長押しは、何もしない
      }
    }
    if (!s_.raw && steady && !s_.armed && ms >= wait_ms_ && !s_.edges) { s_.armed = true; wait_ms_ = c_.btn_arm_ms; }   // 離れているのを見届けてから受け付ける
    if (s_.one && !s_.raw && now >= s_.up + (uint64_t)c_.btn_double_ms * 1000) { s_.one = false; return Short; }         // 続きが来なかったので1回
    return None;
  }
 private:
  void lock() { s_.armed = s_.one = false; wait_ms_ = c_.btn_bad_ms; }
  const Config& c_;
  struct {
    bool raw = false, down = false, armed = false;
    bool blip = false, dirty = false;           // 押している途中で切れた / この1回は数えない
    bool calm = false;                          // 押す前の数秒が静かだった。長押しはこの時だけ数える
    bool one = false, second = false;           // 1回押して続きを待っている / 今のは2回目
    int n = 0, edges = 0;
    uint64_t since = 0, at = 0, up = 0, last = 0, leak = 0;
  } s_;
  uint32_t wait_ms_ = 500;
};
}  // namespace ns1
