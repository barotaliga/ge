// The book's rows cut from their templates, and the backtracking match of a line against one.
//
// ge:summary ObituaryBook: a key read into its meaning, a template into parts, a line matched
// ge:keywords obituary obituaries obituary_book match template backtracking names
// ge:skill shooter ui
// ge:test tests/shooter_obituaries_test.cpp
#include "shooter/obituaries.hpp"

#include <algorithm>
#include <cctype>

namespace ge::shooter {

namespace {

char plain(char c) { return static_cast<char>(static_cast<unsigned char>(c) & 127); }

bool all_digits(std::string_view w) {
  return !w.empty() && std::all_of(w.begin(), w.end(), [](char c) { return c >= '0' && c <= '9'; });
}

bool known(std::span<const std::string> names, std::string_view name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}

// One way a line fits a row's parts.
struct Fit {
  std::string_view victim, killer;
};

// Matches `parts[k..]` against `line[at..]`. Every fit found goes to `take`, which returns true
// to stop the search.
template <typename Parts, typename Take>
bool match(const Parts& parts, size_t k, std::string_view line, size_t at, Fit fit,
           const Take& take) {
  if (k == parts.size()) return at == line.size() && take(fit);
  const std::string& text = parts[k].text;
  const int slot = parts[k].slot;
  if (slot == 0) {
    if (line.size() - at < text.size()) return false;
    for (size_t i = 0; i < text.size(); ++i)
      if (plain(line[at + i]) != text[i]) return false;
    return match(parts, k + 1, line, at + text.size(), fit, take);
  }
  // A slot takes at least one character, up to wherever the rest fits; a pronoun's is one word.
  for (size_t end = at + 1; end <= line.size(); ++end) {
    if (slot == 3 && line[end - 1] == ' ') break;
    Fit next = fit;
    const std::string_view got = line.substr(at, end - at);
    if (slot == 1) next.victim = got;
    if (slot == 2) next.killer = got;
    if (match(parts, k + 1, line, end, next, take)) return true;
  }
  return false;
}

}  // namespace

bool ObituaryBook::add(std::string_view key, std::string_view text) {
  Row row;
  // The key's words.
  std::vector<std::string_view> words;
  for (size_t at = 0; at <= key.size();) {
    size_t end = key.find('_', at);
    if (end == std::string_view::npos) end = key.size();
    words.push_back(key.substr(at, end - at));
    at = end + 1;
  }
  const std::string_view kind = words.empty() ? std::string_view() : words[0];
  if (kind == "obit" || kind == "pent")
    row.kind = FragKind::frag;
  else if (kind == "tk")
    row.kind = FragKind::teamkill;
  else if (kind == "self")
    row.kind = FragKind::self;
  else if (kind == "world")
    row.kind = FragKind::world;
  else
    return false;
  for (size_t i = 1; i < words.size(); ++i) {
    const std::string_view w = words[i];
    if (w == "gib")
      row.gib = true;
    else if (w == "quad")
      row.quad = true;
    else if (i == 1 && !all_digits(w))
      row.weapon = std::string(w);
  }
  // The template's parts.
  bool named = false;
  std::string run;
  const auto flush = [&] {
    if (run.empty()) return;
    row.fixed += run.size();
    row.parts.push_back({run, 0});
    run.clear();
  };
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '^') continue;
    if (c != '%' || i + 1 >= text.size()) {
      run += plain(c);
      continue;
    }
    const char m = text[++i];
    if (m == 'n') break;  // the line's end: what follows is another line's
    if (m >= '1' && m <= '4') {
      flush();
      row.parts.push_back({"", m <= '2' ? m - '0' : 3});
      named |= m <= '2';
    } else {
      run += plain(m);
    }
  }
  // Blanks at a template's end are the game's stray ones: a line is read with its own cut.
  while (!run.empty() && run.back() == ' ') run.pop_back();
  flush();
  if (!named) return false;
  const auto pos =
      std::find_if(rows_.begin(), rows_.end(), [&](const Row& r) { return r.fixed < row.fixed; });
  rows_.insert(pos, std::move(row));
  return true;
}

std::optional<Obituary> ObituaryBook::read(std::string_view line,
                                           std::span<const std::string> names) const {
  while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' '))
    line.remove_suffix(1);
  if (line.empty()) return std::nullopt;
  for (const Row& row : rows_) {
    Fit first, best;
    bool any = false, sure = false;
    match(row.parts, 0, line, 0, Fit{}, [&](const Fit& f) {
      if (!any) first = f, any = true;
      const bool ok = (f.victim.empty() || known(names, f.victim)) &&
                      (f.killer.empty() || known(names, f.killer));
      if (ok) best = f, sure = true;
      return ok;  // a fit whose names are all known ends the search
    });
    if (!any) continue;
    const Fit& f = sure ? best : first;
    Obituary o;
    o.kind = row.kind;
    o.victim = std::string(f.victim);
    o.killer = std::string(f.killer);
    o.weapon = row.weapon;
    o.gib = row.gib;
    o.quad = row.quad;
    return o;
  }
  return std::nullopt;
}

}  // namespace ge::shooter
