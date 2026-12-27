// WHAT A PLAYER TYPES IN A SEARCH LINE, read into words the same way everywhere (recordings,
// servers), and text made plain so that capitals and accents do not matter.
//
//   dm3 "red alert"     two words, the second with a space in it
//   -bots               a word to leave out
//   map:dm3             a word for one place; `player:"the one"` too
//
// Each search says which places it knows and what it makes of one it does not. A word half typed is
// handed on as it stands: `map:` has a place and no text, a lone `-` or `""` nothing at all.
//
// ge:summary A search line read into words (quotes, a minus, a place before a colon), plain letters
// ge:keywords search words query tokenizer quotes exclude place colon plain-letters accents
// ge:keywords case-fold unaccented search-line
// ge:skill replay net
// ge:test tests/core_search_words_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ge::core {

struct SearchWord {
  bool leave_out = false;  // a minus stood before it
  bool quoted = false;     // some of it stood in quotes
  std::string whole;       // all of it, minus and quotes off
  std::string place;       // before its first colon outside quotes; "": no colon
  std::string text;        // after that colon, or the whole
};

// In plain letters, in their order.
std::vector<SearchWord> read_search_words(std::string_view typed);

// Small letters with no accents (Latin; Greek and Cyrillic lose their capitals alone), control
// characters as spaces.
std::string plain_letters(std::string_view utf8);

}  // namespace ge::core
