// THE WORDS RETURN TO CASTLE WOLFENSTEIN'S ANIMATION FILES ARE READ IN: a figure's table
// (`wolfanim.cfg`, rtcw_anim_table.hpp) and its script (`wolfanim.script`, rtcw_anim_script.hpp)
// are read word by word with one rule, kept here so both read a file alike.
//
// - **White space** is every byte at or below a space, a byte past 127 included (the game reads
//   bytes as signed). `//` runs to the line's end, `/* */` to its close.
// - **A word** runs to the next white-space byte; a word that starts with `"` runs to the next `"`
//   (or the text's end) and leaves its quotes off. A bare word of 1024 bytes or more is no word.
// - **On one line** (`word(true)`): a line end before the next word ends the read with nothing,
//   AND THE LINE END IS SPENT: the next read starts on the next line's first word.
// - **Back** (`back`) puts the cursor where it stood before the last read, so the word (or the
//   line end) is read again; `unread` puts it at the start of the last word.
//
// ge:summary The word cursor Return to Castle Wolfenstein's animation table and script are read by
// ge:keywords rtcw anim-words word-cursor same-line comment quoted-word back unread wolfanim
// ge:skill classic
// ge:test tests/rtcw_anim_table_test.cpp
#pragma once

#include "shooters_edge/rtcw/defs/rtcw_built.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace ge::classic::rtcw_anim {

inline constexpr size_t kLongestWord = 1024;

class Words {
 public:
  explicit Words(std::string_view text) : text_(text) {}

  // The next word ("" at the end, or with `same_line` at a line end).
  std::string_view word(bool same_line = false) {
    before_ = at_;
    before_line_ = line_;
    quoted_ = false;
    bool crossed = false;
    for (;;) {
      while (at_ < text_.size() && signed_at(at_) <= ' ') {
        if (text_[at_] == '\n') {
          ++line_;
          crossed = true;
        }
        ++at_;
      }
      if (at_ >= text_.size()) return {};
      if (crossed && same_line) return {};
      if (text_[at_] == '/' && at_ + 1 < text_.size() && text_[at_ + 1] == '/') {
        while (at_ < text_.size() && text_[at_] != '\n') ++at_;
      } else if (text_[at_] == '/' && at_ + 1 < text_.size() && text_[at_ + 1] == '*') {
        at_ += 2;
        while (at_ < text_.size() &&
               !(text_[at_] == '*' && at_ + 1 < text_.size() && text_[at_ + 1] == '/')) {
          if (text_[at_] == '\n') ++line_;
          ++at_;
        }
        if (at_ < text_.size()) at_ += 2;
      } else {
        break;
      }
    }
    start_ = at_;
    if (text_[at_] == '"') {
      quoted_ = true;
      const size_t open = ++at_;
      while (at_ < text_.size() && text_[at_] != '"') {
        if (text_[at_] == '\n') ++line_;
        ++at_;
      }
      const std::string_view inside = text_.substr(open, at_ - open);
      if (at_ < text_.size()) ++at_;
      return inside.substr(0, kLongestWord);
    }
    const size_t first = at_;
    while (at_ < text_.size() && signed_at(at_) > ' ') ++at_;
    if (at_ - first >= kLongestWord) return {};
    return text_.substr(first, at_ - first);
  }

  // Back to where the cursor stood before the last read.
  void back() {
    at_ = before_;
    line_ = before_line_;
  }
  // Back to the start of the last word read (its line kept).
  void unread() { at_ = start_; }

  bool quoted() const { return quoted_; }
  // The line the cursor is on, from 1.
  int32_t line() const { return line_; }

 private:
  int signed_at(size_t i) const { return static_cast<signed char>(text_[i]); }

  std::string_view text_;
  size_t at_ = 0, before_ = 0, start_ = 0;
  int32_t line_ = 1, before_line_ = 1;
  bool quoted_ = false;
};

// Whether two words are the same without regard to case.
inline bool same(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; };
    if (low(a[i]) != low(b[i])) return false;
  }
  return true;
}

// A whole number as the game reads one: blanks skipped, a sign, then digits; 0 when none.
inline int32_t whole(std::string_view s) {
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || (s[i] >= '\t' && s[i] <= '\r'))) ++i;
  bool minus = false;
  if (i < s.size() && (s[i] == '+' || s[i] == '-')) minus = s[i++] == '-';
  uint32_t v = 0;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') v = v * 10u + uint32_t(s[i++] - '0');
  return minus ? int32_t(0u - v) : int32_t(v);
}

}  // namespace ge::classic::rtcw_anim
