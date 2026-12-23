// A SERVER RULE'S VALUE READ: the text a rule was set to (`ServerConfig::rules`, empty when unset)
// and a value of several words split into them, for the rules that hold a few numbers in one
// setting (`sv_idlekick_time "300 30 watch"`, `sv_playcaps "16 8 1"`).
//
// ge:summary A server rule's set text, and a value of several words read as words and numbers
// ge:keywords rule-value rule_text rule_words rule_number several-words setting-parse
// ge:skill net
// ge:test tests/server_order_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "server/server.hpp"

namespace ge::server {

// What `name` was set to; "" when nobody set it.
inline std::string_view rule_text(const ServerConfig& c, const char* name) {
  const auto it = c.rules.find(name);
  return it == c.rules.end() ? std::string_view{} : std::string_view(it->second);
}

// `text` split at its blanks.
inline std::vector<std::string_view> rule_words(std::string_view text) {
  std::vector<std::string_view> out;
  while (true) {
    const size_t from = text.find_first_not_of(" \t");
    if (from == std::string_view::npos) return out;
    text.remove_prefix(from);
    const size_t to = text.find_first_of(" \t");
    out.push_back(text.substr(0, to));
    if (to == std::string_view::npos) return out;
    text.remove_prefix(to);
  }
}

// `word` read whole as a number 0..`most` (digits alone); false when it is not one.
inline bool rule_number(std::string_view word, int most, int& out) {
  if (word.empty() || word.size() > 7) return false;
  int n = 0;
  for (const char ch : word) {
    if (ch < '0' || ch > '9') return false;
    n = n * 10 + (ch - '0');
  }
  if (n > most) return false;
  out = n;
  return true;
}

}  // namespace ge::server
