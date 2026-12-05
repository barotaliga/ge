// Quake III Arena's info lists (q3_info_lists.hpp).
//
// ge:summary Quake III Arena's info lists read into blocks of key and value
// ge:keywords q3 info-list q3_info_lists brace-blocks
// ge:skill classic shooter
// ge:test tests/classic_q3_info_lists_test.cpp
#include "shooters_edge/q3/defs/q3_info_lists.hpp"

#include <algorithm>

namespace ge::classic {

namespace {

// The next word of `text` from `at` on: a quoted run without its quotes, a brace alone, or a
// run of letters; false at the end. Remarks and blanks are passed over.
bool next_word(std::string_view text, size_t& at, std::string& word) {
  for (;;) {
    while (at < text.size() && static_cast<unsigned char>(text[at]) <= ' ') ++at;
    if (at + 1 < text.size() && text[at] == '/' && text[at + 1] == '/') {
      at = std::min(text.find('\n', at), text.size());
      continue;
    }
    break;
  }
  if (at >= text.size()) return false;
  word.clear();
  if (text[at] == '"') {
    const size_t shut = std::min(text.find('"', at + 1), text.size());
    word = text.substr(at + 1, shut - at - 1);
    at = std::min(shut + 1, text.size());
    return true;
  }
  if (text[at] == '{' || text[at] == '}') {
    word = text[at++];
    return true;
  }
  const size_t from = at;
  while (at < text.size() && static_cast<unsigned char>(text[at]) > ' ' && text[at] != '{' &&
         text[at] != '}' && text[at] != '"')
    ++at;
  word = text.substr(from, at - from);
  return true;
}

}  // namespace

std::string q3_small(std::string_view text) {
  std::string out(text);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

std::vector<Q3InfoBlock> q3_info_lists(std::string_view text) {
  std::vector<Q3InfoBlock> out;
  std::string word, value;
  for (size_t at = 0; next_word(text, at, word);) {
    if (word != "{") continue;  // nothing outside a block counts
    Q3InfoBlock block;
    while (next_word(text, at, word) && word != "}") {
      if (word == "{" || !next_word(text, at, value) || value == "}") break;
      block.pairs.emplace_back(q3_small(word), value);
    }
    out.push_back(std::move(block));
  }
  return out;
}

std::string_view q3_info_value(const Q3InfoBlock& block, std::string_view key) {
  for (auto it = block.pairs.rbegin(); it != block.pairs.rend(); ++it)
    if (it->first == key) return it->second;
  return {};
}

}  // namespace ge::classic
