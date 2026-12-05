// Short names (short_names.hpp): the fold a name is compared by, the list's cut, the team's cut.
//
// ge:summary short_name and short_names defined: the folded compare, the list, a team's shared tag
// ge:keywords short-names short_name clan-tag prefix team-tag fold
// ge:skill classic ui
// ge:test tests/classic_short_names_test.cpp
#include "shooters_edge/classic/short_names.hpp"

#include <algorithm>

namespace ge::classic {

namespace {

// The letter a byte draws, lower case: the font's second half is its first in gold, its gold
// figures and brackets are figures and brackets; any other mark is itself.
char fold(char raw) {
  auto c = static_cast<unsigned char>(static_cast<unsigned char>(raw) & 0x7f);
  if (c >= 18 && c <= 27) c = static_cast<unsigned char>('0' + (c - 18));
  if (c == 16) c = '[';
  if (c == 17) c = ']';
  if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c - 'A' + 'a');
  return static_cast<char>(c);
}

bool word_char(char folded) {
  return (folded >= 'a' && folded <= 'z') || (folded >= '0' && folded <= '9');
}

bool starts_with_folded(std::string_view name, std::string_view tag) {
  if (tag.size() > name.size()) return false;
  for (size_t i = 0; i < tag.size(); ++i)
    if (fold(name[i]) != fold(tag[i])) return false;
  return true;
}

// `name` from `cut` on, less the spaces there; the whole name when that is nothing.
std::string_view rest_of(std::string_view name, size_t cut) {
  while (cut < name.size() && fold(name[cut]) == ' ') cut++;
  return cut < name.size() ? name.substr(cut) : name;
}

// How many bytes two names share at the front, folded.
size_t shared_front(std::string_view a, std::string_view b) {
  const size_t n = std::min(a.size(), b.size());
  size_t i = 0;
  while (i < n && fold(a[i]) == fold(b[i])) i++;
  return i;
}

// `text` less the colour marks a name may carry (a caret and the character after it; two carets
// are one shown), into `out`.
void without_colours(std::string_view text, std::string& out) {
  out.clear();
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '^' && i + 1 < text.size()) {
      if (text[i + 1] == '^') out += '^';  // two carets: one shown
      ++i;
      continue;
    }
    out += text[i];
  }
}

}  // namespace

std::string_view short_name(std::string_view name, std::string_view prefixes) {
  size_t best = 0;
  for (size_t at = 0; at < prefixes.size();) {
    const size_t from = prefixes.find_first_not_of(" \t", at);
    if (from == std::string_view::npos) break;
    const size_t to = std::min(prefixes.find_first_of(" \t", from), prefixes.size());
    const std::string_view tag = prefixes.substr(from, to - from);
    if (tag.size() > best && starts_with_folded(name, tag)) best = tag.size();
    at = to;
  }
  return best == 0 ? name : rest_of(name, best);
}

void short_names(std::span<const std::string> names, std::span<const std::string> teams,
                 const ShortNames& how, std::span<std::string> out) {
  const size_t n = std::min(names.size(), out.size());
  const auto team_of = [&](size_t i) {
    return i < teams.size() ? std::string_view(teams[i]) : std::string_view();
  };
  for (size_t i = 0; i < n; ++i) {
    std::string_view shown = short_name(names[i], how.prefixes);
    // The team's own tag, where the list took nothing: the longest front this name shares with
    // another of its team, back to its last mark.
    if (how.team_tags && shown.size() == names[i].size() && !team_of(i).empty()) {
      size_t tag = 0;
      for (size_t k = 0; k < names.size(); ++k) {
        if (k == i || names[k].empty() || team_of(k) != team_of(i)) continue;
        size_t front = shared_front(names[i], names[k]);
        while (front > 0 && word_char(fold(names[i][front - 1]))) front--;
        tag = std::max(tag, front);
      }
      if (tag > 0) shown = rest_of(shown, tag);
    }
    // The HUD draws a name in its side's colour: the name's own colour marks are left out.
    if (shown.find('^') != std::string_view::npos) {
      thread_local std::string plain;
      without_colours(shown, plain);
      if (out[i] != plain) out[i] = plain;
    } else if (out[i] != shown) {
      out[i].assign(shown);
    }
  }
}

}  // namespace ge::classic
