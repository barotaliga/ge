// THE GENERATION'S PLAIN WORD READER: the reader its games use for their plain text files (level
// scripts, arena and bot lists, entity text, a character's settings), where a file is words,
// quoted runs and comments and nothing more; no preprocessor (script_reader.hpp is the C-like one).
//
// - **White space** is every byte at or below a space, and every byte past 127 (the bytes are
//   compared signed, so those read below a space; inside a quoted word they are kept). A newline
//   skipped as white space counts a line. A zero byte ends the text, as its end does.
// - **Comments**: `//` runs to the end of its line (the newline is then white space), `/* */` to
//   its closing mark or the text's end; both are skipped as white space, and a newline inside a
//   `/* */` comment is not counted.
// - **Words**: one opening with a double quote runs to the next double quote or the text's end,
//   the quotes dropped; it may hold spaces and newlines, and its newlines are not counted. Any
//   other word runs to the next byte at or below a space; the newline that ends one is counted
//   when the word is read and again when it is skipped as white space after it, so `line()`
//   runs ahead of the line a word stands on, as the games' own counts do.
// - **The line's end**: `next(word, false)` gives an empty word, and true, when a newline was
//   skipped before the next word; the white space is consumed, so the call after it reads on. A
//   caller reads the rest of a line word by word and stops at the empty word.
// - **Length**: a word holds at most `kMostWordBytes`. A quoted word keeps its first
//   `kMostWordBytes`; an unquoted word of that length or more comes back empty.
// - **The end**: at the text's end `next` gives false and an empty word, and keeps doing so.
//
// ge:summary The generation's plain word reader: words, quoted runs, comments, the line's end
// ge:keywords word-reader words next-word plain-text level-script quoted comment line-count
// ge:keywords cross-lines rest-of-line wordreader tokens arena-file entity-text
// ge:skill gen3
// ge:test tests/gen3_words_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace ge::gen3 {

inline constexpr size_t kMostWordBytes = 1024;

class WordReader {
 public:
  explicit WordReader(std::string_view text) : text_(text) {}

  // The next word into `word`: false at the text's end. With `cross_lines` false, an empty word
  // when a newline comes before it (and true).
  bool next(std::string& word, bool cross_lines = true);
  // The lines counted so far, from 1.
  int32_t line() const { return line_; }
  // Where the reader stands in the text (the byte after the last one it consumed).
  size_t position() const { return pos_; }

 private:
  // A byte as a signed one: past 127 it reads below a space.
  int at(size_t i) const { return i < text_.size() ? static_cast<signed char>(text_[i]) : 0; }

  std::string_view text_;
  size_t pos_ = 0;
  int32_t line_ = 1;
  bool ended_ = false;
};

}  // namespace ge::gen3
