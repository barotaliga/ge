// The definitions behind find_names.hpp.
//
// ge:summary The console's four-step name search, defined
// ge:keywords find_names fuzzy search subsequence contains help-text
// ge:skill console
// ge:test tests/console_find_names_test.cpp
#include "console/find_names.hpp"

#include <algorithm>
#include <set>
#include <tuple>

#include "console/console.hpp"

namespace ge::console {

namespace {

constexpr size_t kLeadMost = 20;  // help_around: the letters shown before the word, at most

bool letters_in_order(std::string_view name, std::string_view word) {
  size_t at = 0;
  for (const char ch : name)
    if (at < word.size() && ch == word[at]) ++at;
  return at == word.size();
}

// `match_name` with both already lower-cased.
FindStep match_lower(const std::string& name, std::string_view help, const std::string& word) {
  const size_t at = name.find(word);
  if (at == 0) return FindStep::starts;
  if (at != std::string::npos) return FindStep::contains;
  if (letters_in_order(name, word)) return FindStep::letters;
  return lower(help).find(word) != std::string::npos ? FindStep::help : FindStep::none;
}

}  // namespace

FindStep match_name(std::string_view name, std::string_view help, std::string_view word) {
  return word.empty() ? FindStep::none : match_lower(lower(name), help, lower(word));
}

std::vector<FoundName> find_names(const Console& c, std::string_view word) {
  std::vector<FoundName> out;
  if (word.empty()) return out;
  const std::string w = lower(word);
  std::set<std::string> seen;
  const auto take = [&](const std::string& name, std::string_view help, bool synonym) {
    if (!seen.insert(name).second) return;
    const FindStep step = match_lower(lower(name), help, w);
    if (step != FindStep::none) out.push_back({name, step, synonym});
  };
  for (const Cvar* v : c.cvars().sorted()) take(v->name, v->help, false);
  for (const auto& [name, alias] : c.aliases()) take(name, {}, false);
  for (const auto& [name, command] : c.commands()) take(name, command.help, false);
  for (const auto& [name, func] : c.funcs()) take(name, {}, false);
  if (c.cvars().synonyms_shown()) {
    for (const Synonym& s : c.cvars().synonyms())
      if (s.part < 0 && s.target != nullptr && !s.target->retired) take(s.name, {}, true);
    for (const auto& [name, target] : c.command_synonyms()) take(name, {}, true);
  }
  std::sort(out.begin(), out.end(), [](const FoundName& a, const FoundName& b) {
    return std::tuple(a.step, a.name.size(), std::string_view(a.name)) <
           std::tuple(b.step, b.name.size(), std::string_view(b.name));
  });
  return out;
}

std::string help_around(std::string_view help, std::string_view word) {
  const size_t at = word.empty() ? std::string::npos : lower(help).find(lower(word));
  if (at == std::string::npos) return "";
  size_t from = 0;
  for (const std::string_view end : {". ", ": "})
    if (const size_t e = help.substr(0, at).rfind(end); e != std::string_view::npos)
      from = std::max(from, e + end.size());
  if (at - from <= kLeadMost) return std::string(help.substr(from));
  const size_t blank = help.find(' ', at - kLeadMost);
  return "..." +
         std::string(help.substr(std::min(at, blank == std::string_view::npos ? at : blank + 1)));
}

}  // namespace ge::console
