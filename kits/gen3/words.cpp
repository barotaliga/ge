// The generation's plain word reader (words.hpp).
//
// ge:summary The plain word reader's steps: white space, comments, quoted and plain words
// ge:keywords word-reader words next-word comment quoted line-count
// ge:skill gen3
// ge:test tests/gen3_words_test.cpp
#include "gen3/words.hpp"

namespace ge::gen3 {

bool WordReader::next(std::string& word, bool cross_lines) {
  word.clear();
  if (ended_) return false;
  bool newline = false;
  int c = 0;
  for (;;) {
    // White space, counting the newlines in it.
    while ((c = at(pos_)) <= ' ') {
      if (c == 0) {
        ended_ = true;
        pos_ = text_.size();
        return false;
      }
      if (c == '\n') {
        ++line_;
        newline = true;
      }
      ++pos_;
    }
    if (newline && !cross_lines) return true;
    if (c == '/' && at(pos_ + 1) == '/') {
      pos_ += 2;
      while (at(pos_) != 0 && at(pos_) != '\n') ++pos_;
    } else if (c == '/' && at(pos_ + 1) == '*') {
      pos_ += 2;
      while (at(pos_) != 0 && !(at(pos_) == '*' && at(pos_ + 1) == '/')) ++pos_;
      if (at(pos_) != 0) pos_ += 2;
    } else {
      break;
    }
  }
  if (c == '"') {
    ++pos_;
    for (;;) {
      c = at(pos_);
      if (c == 0) {
        // The text ended inside the quotes: this word is the last.
        pos_ = text_.size();
        ended_ = true;
        return true;
      }
      ++pos_;
      if (c == '"') return true;
      if (word.size() < kMostWordBytes) word.push_back(static_cast<char>(c));
    }
  }
  size_t len = 0;
  do {
    if (len < kMostWordBytes) {
      word.push_back(static_cast<char>(c));
      ++len;
    }
    ++pos_;
    c = at(pos_);
    if (c == '\n') ++line_;
  } while (c > ' ');
  if (len == kMostWordBytes) word.clear();
  return true;
}

}  // namespace ge::gen3
