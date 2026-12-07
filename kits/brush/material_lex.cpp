// Material scripts' text and the word cursor (material_lex.hpp).
//
// ge:summary Material scripts cleaned of comments and joined; words read off the joined text
// ge:keywords material script lexer token word cursor comment clean script-text
// ge:skill brush
// ge:test tests/brush_material_test.cpp
#include "brush/material_lex.hpp"

#include <algorithm>

namespace ge::brush::material_lex {

namespace {

// A byte that parts words: a control or a space, or anything from 128 up.
bool parts_words(char c) { return static_cast<signed char>(c) <= 32; }

int line_ends(std::string_view run) { return int(std::count(run.begin(), run.end(), '\n')); }

}  // namespace

size_t ScriptText::add(std::string_view file, std::string_view text) {
  text = text.substr(0, text.find('\0'));
  const auto file_index = uint32_t(files_.size());
  files_.emplace_back(file);
  chars_.push_back('\n');
  const size_t first = chars_.size();
  marks_.push_back({first, file_index, 1});

  enum class Gap : uint8_t { none, space, line };
  Gap gap = Gap::none;
  int line = 1;
  size_t i = 0;
  while (i < text.size()) {
    const char c = text[i];
    const std::string_view two = text.substr(i, 2);
    if (two == "//") {  // gone to the line's end; the line end itself is read next
      i = std::min(text.find('\n', i), text.size());
      continue;
    }
    if (two == "/*") {  // gone with no gap left behind; `/*/` is a whole comment here
      const size_t close = text.find("*/", i);
      const size_t after = close == std::string_view::npos ? text.size() : close + 2;
      line += line_ends(text.substr(i, after - i));
      i = after;
      continue;
    }
    if (c == '\n' || c == '\r') {
      gap = Gap::line;
      line += c == '\n';
      ++i;
      continue;
    }
    if (c == ' ' || c == '\t') {
      if (gap == Gap::none) gap = Gap::space;
      ++i;
      continue;
    }
    if (gap == Gap::line) {
      chars_.push_back('\n');
      marks_.push_back({chars_.size(), file_index, line});
    } else if (gap == Gap::space) {
      chars_.push_back(' ');
    }
    gap = Gap::none;
    if (c != '"') {
      chars_.push_back(c);
      ++i;
      continue;
    }
    const size_t close = text.find('"', i + 1);  // a quoted run is kept byte for byte
    const size_t after = close == std::string_view::npos ? text.size() : close + 1;
    chars_.append(text.substr(i, after - i));
    line += line_ends(text.substr(i, after - i));
    i = after;
  }
  return first;
}

const ScriptText::LineMark& ScriptText::mark_at(size_t at) const {
  static const LineMark kNone{0, 0, 0};
  if (marks_.empty()) return kNone;
  auto next = std::upper_bound(marks_.begin(), marks_.end(), at,
                               [](size_t pos, const LineMark& m) { return pos < m.at; });
  return next == marks_.begin() ? marks_.front() : *(next - 1);
}

std::string_view ScriptText::file_at(size_t at) const {
  return files_.empty() ? std::string_view() : std::string_view(files_[mark_at(at).file]);
}

int ScriptText::line_at(size_t at) const { return mark_at(at).line; }

std::string ScriptText::where(size_t at) const {
  std::string out(file_at(at));
  out.append(":").append(std::to_string(line_at(at)));
  return out;
}

std::string_view Cursor::word(bool same_line) {
  const size_t end = text_.size();
  bool crossed = false;
  for (;;) {
    while (at_ < end && parts_words(text_[at_])) crossed = (text_[at_++] == '\n') || crossed;
    if (at_ >= end || (crossed && same_line)) {
      word_at_ = at_;
      return {};
    }
    const std::string_view two = text_.substr(at_, 2);
    if (two == "//") {
      at_ = std::min(text_.find('\n', at_ + 2), end);
    } else if (two == "/*") {
      const size_t close = text_.find("*/", at_ + 2);
      at_ = close == std::string_view::npos ? end : close + 2;
    } else {
      break;
    }
  }
  word_at_ = at_;
  if (text_[at_] == '"') {
    const size_t from = at_ + 1;
    const size_t close = text_.find('"', from);
    const size_t to = close == std::string_view::npos ? end : close;
    at_ = close == std::string_view::npos ? end : close + 1;
    return text_.substr(from, std::min(to - from, kLongestWord));
  }
  const size_t from = at_;
  do ++at_;
  while (at_ < end && !parts_words(text_[at_]));
  if (at_ - from >= kLongestWord) return {};
  return text_.substr(from, at_ - from);
}

void Cursor::skip_line() {
  const size_t line_end = text_.find('\n', at_);
  at_ = line_end == std::string_view::npos ? text_.size() : line_end + 1;
}

void Cursor::skip_block() {
  int depth = 0;
  do {
    const std::string_view w = word();
    if (w == "{") ++depth;
    if (w == "}") --depth;
  } while (depth != 0 && !at_end());
}

}  // namespace ge::brush::material_lex
