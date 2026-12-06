// THE TEXT MATERIAL SCRIPTS ARE READ FROM (material.hpp § The text), and the cursor that reads
// words off it. Kept apart from the reader so the two rules that decide what a script MEANS
// before any word is known are in one place: how a file is cleaned, and what a word is.
//
// - `ScriptText::add` cleans one file onto the end of the text and remembers which file and line
//   each cleaned line came from (`where`), so a fault can name its place in the script.
// - `Cursor::word` reads the next word. With `same_line`, a line end before the next word ends
//   the read with nothing, AND THE LINE END IS SPENT: the read after it starts on the next line.
//   A value left off the end of a line therefore does not swallow the next line's first word,
//   but a second read for a missing value does.
// - `Cursor::skip_line` runs to just past the next line end; `skip_block` reads one word and, if
//   it opened a block, every word to the block's own closing brace. Only a word that IS `{` or
//   `}` counts there; inside a definition the reader takes any word that STARTS with one.
//
// ge:summary Material scripts' text: a file cleaned of comments, the joined text, the word cursor
// ge:keywords material script lexer token word cursor comment clean script-text skip_block
// ge:keywords skip_line same-line where line-number
// ge:skill brush
// ge:test tests/brush_material_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ge::brush::material_lex {

inline constexpr size_t kLongestWord =
    1024;  // a quoted word is cut here; a bare one this long is nothing

class ScriptText {
 public:
  // Starts a file: a line end, then `text` (to its first zero byte) cleaned. Returns the offset
  // the file's first cleaned byte has in `chars()`.
  size_t add(std::string_view file, std::string_view text);

  std::string_view chars() const { return chars_; }
  // "scripts/x.shader:12" for the cleaned byte at `at`.
  std::string where(size_t at) const;
  std::string_view file_at(size_t at) const;
  int line_at(size_t at) const;

 private:
  struct LineMark {
    size_t at;      // the first cleaned byte of a cleaned line
    uint32_t file;  // index into files_
    int line;       // the source line that byte stood on
  };
  const LineMark& mark_at(size_t at) const;
  std::string chars_;
  std::vector<std::string> files_;
  std::vector<LineMark> marks_;
};

class Cursor {
 public:
  Cursor(std::string_view text, size_t at) : text_(text), at_(at) {}

  // The next word; empty at the text's end, for a bare word of kLongestWord bytes or more, and,
  // with `same_line`, when a line end comes first.
  std::string_view word(bool same_line = false);
  void skip_line();
  void skip_block();

  size_t at() const { return at_; }
  // Where the word last returned began (the text's end when there was none).
  size_t word_at() const { return word_at_; }
  bool at_end() const { return at_ >= text_.size(); }

 private:
  std::string_view text_;
  size_t at_ = 0;
  size_t word_at_ = 0;
};

}  // namespace ge::brush::material_lex
