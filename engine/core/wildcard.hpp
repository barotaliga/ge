// WILDCARD PATTERNS: `*` for any run of characters (none too), `?` for exactly one, and with
// escapes on, `\` before a character to take it literally. The pattern is cut at its stars into
// pieces: the first piece must open the text and the last must close it, and each piece between
// is found at its leftmost place after the one before; leftmost is never worse, so no search
// backtracks. Used by the file search (`vfs::glob_match`, case folded), the chat filters
// (`console::chat_text_matches`, escapes on), the server's vote lists
// (`server::vote_pattern_match`) and its macro and map filters (`server::wildcard_match`, escapes
// on).
//
// ge:summary Wildcard match (`*`, `?`, optional `\` escapes, optional case folding) by pieces
// ge:keywords wildcard glob pattern match star question-mark escape case-fold
// ge:skill write-code
// ge:test tests/core_wildcard_test.cpp
#pragma once

#include <string_view>
#include <vector>

namespace ge::core {

struct WildcardRules {
  bool fold_case = false;  // ASCII letters match either case
  bool escapes = false;    // `\c` is the character c itself
};

namespace wildcard_detail {

// One character of a piece: a literal, or (any) the `?` that takes whatever stands there.
struct Cell {
  char c = 0;
  bool any = false;
};

inline char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

inline bool fits(const std::vector<Cell>& piece, std::string_view text, size_t at, bool fold) {
  if (at + piece.size() > text.size()) return false;
  for (size_t i = 0; i < piece.size(); ++i) {
    const Cell& cell = piece[i];
    const char t = text[at + i];
    if (!cell.any && (fold ? lower(cell.c) != lower(t) : cell.c != t)) return false;
  }
  return true;
}

}  // namespace wildcard_detail

// True when the whole of `text` is matched by the whole of `pattern`. With escapes on, a `\`
// that ends the pattern escapes nothing and matches nothing.
inline bool wildcard_match(std::string_view pattern, std::string_view text,
                           WildcardRules rules = {}) {
  using wildcard_detail::Cell;
  std::vector<std::vector<Cell>> pieces(1);
  for (size_t i = 0; i < pattern.size(); ++i) {
    const char c = pattern[i];
    if (rules.escapes && c == '\\') {
      if (i + 1 == pattern.size()) return false;
      pieces.back().push_back({pattern[++i], false});
    } else if (c == '*') {
      pieces.emplace_back();
    } else {
      pieces.back().push_back({c, c == '?'});
    }
  }
  const bool fold = rules.fold_case;
  if (pieces.size() == 1)
    return pieces[0].size() == text.size() && wildcard_detail::fits(pieces[0], text, 0, fold);
  const std::vector<Cell>& head = pieces.front();
  const std::vector<Cell>& tail = pieces.back();
  if (!wildcard_detail::fits(head, text, 0, fold)) return false;
  size_t from = head.size();
  if (tail.size() > text.size() || text.size() - tail.size() < from) return false;
  const size_t end = text.size() - tail.size();  // the tail's place, and where the middle stops
  for (size_t k = 1; k + 1 < pieces.size(); ++k) {
    const std::vector<Cell>& piece = pieces[k];
    size_t at = from;
    while (at + piece.size() <= end && !wildcard_detail::fits(piece, text, at, fold)) ++at;
    if (at + piece.size() > end) return false;
    from = at + piece.size();
  }
  return wildcard_detail::fits(tail, text, end, fold);
}

}  // namespace ge::core
