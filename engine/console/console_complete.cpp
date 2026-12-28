// The console's names completed and corrected: every name with a prefix, a word's argument values,
// and the nearest name to a mistyped one.
//
// ge:summary The console's completion: complete, arg_values, suggest
// ge:keywords completion complete tab arg_values set_arg_values suggest did-you-mean edit-distance
// ge:skill console
// ge:test tests/console_console_test.cpp
#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"

namespace ge::console {

std::vector<std::string> Console::complete(std::string_view prefix) const {
  const std::string p = lower(prefix);
  std::vector<std::string> out;
  auto take = [&](const std::string& n) {
    if (n.compare(0, p.size(), p) == 0) out.push_back(n);
  };
  for (const auto& [n, c] : commands_) take(n);
  for (const auto& [n, a] : aliases_) take(n);
  for (const auto& [n, f] : funcs_) take(n);
  for (const Cvar* c : cvars_.sorted()) take(c->name);
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

namespace {

size_t edit_distance(std::string_view a, std::string_view b) {
  std::vector<size_t> row(b.size() + 1);
  for (size_t j = 0; j <= b.size(); ++j) row[j] = j;
  for (size_t i = 1; i <= a.size(); ++i) {
    size_t prev = row[0];
    row[0] = i;
    for (size_t j = 1; j <= b.size(); ++j) {
      const size_t cur = row[j];
      row[j] = std::min({row[j] + 1, row[j - 1] + 1, prev + (a[i - 1] == b[j - 1] ? 0 : 1)});
      prev = cur;
    }
  }
  return row[b.size()];
}

}  // namespace

void Console::set_arg_values(std::string_view word, ArgValues values) {
  if (values)
    arg_values_[lower(word)] = std::move(values);
  else
    arg_values_.erase(lower(word));
}

std::vector<std::string> Console::arg_values(std::string_view word) const {
  auto it = arg_values_.find(lower(word));
  if (it == arg_values_.end()) {  // a game's spelling of a command completes as the command does
    const auto syn = command_synonyms_.find(lower(word));
    if (syn != command_synonyms_.end()) it = arg_values_.find(syn->second.target);
  }
  return it != arg_values_.end() ? it->second() : std::vector<std::string>();
}

std::string Console::suggest(std::string_view name) const {
  const std::string n = lower(name);
  std::string best;
  size_t best_d = 3;
  for (const std::string& c : complete("")) {
    if (c == n) continue;
    const size_t d = edit_distance(n, c);
    if (d < best_d) {
      best_d = d;
      best = c;
    }
  }
  return best;
}

}  // namespace ge::console
