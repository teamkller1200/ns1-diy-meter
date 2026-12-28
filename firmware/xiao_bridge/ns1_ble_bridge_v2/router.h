// 1行ずつに区切って行き先を決める。XIAOのスケッチ、ブラウザの試運転、PCのテストが同じこのファイルを使う。
#pragma once
class LineSplit {
 public:
  // 1文字入れる。1行そろったら長さ（改行込み）を返し、buf()で読める。長すぎる行と、$で始まらないごみは捨てる
  int feed(char c) {
    if (done_) { n_ = 0; done_ = false; }
    if (c == '$') { n_ = 0; on_ = true; }
    if (!on_) return 0;
    if (n_ >= kMax) { on_ = false; n_ = 0; return 0; }
    b_[n_++] = c;
    if (c != '\n') return 0;
    on_ = false; done_ = true;
    return n_;
  }
  const char* buf() const { return b_; }
  void clear() { n_ = 0; on_ = done_ = false; }      // 接続が切れた時、途中の行を次につなげない
 private:
  static constexpr int kMax = 400;                    // CDIの一番長い行（31点のカーブ）でも250字ほど
  char b_[kMax];
  int n_ = 0;
  bool on_ = false, done_ = false;
};
// スマホから来た行: $M で始まればメーター宛て。それ以外は全部CDI宛てで、これまでと同じ
inline bool to_meter(const char* line) { return line[0] == '$' && line[1] == 'M'; }
// CDIから来た行: 回転数の報告（$T,）だけメーターにも渡す
inline bool is_cdi_report(const char* line) { return line[0] == '$' && line[1] == 'T' && line[2] == ','; }
