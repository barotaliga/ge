// The two names read once, then held against a recording's sides and against its file's name.
//
// ge:summary Two names held against a recording's sides, its file's name and its folders
// ge:keywords versus vs opponents two-sides search file-name glued whole-words
// ge:skill replay
// ge:test tests/replay_library_versus_test.cpp
#include "replay/library_versus.hpp"

#include <algorithm>
#include <utility>
#include <vector>

namespace ge::replay {

namespace {

bool figure(char c) { return c >= '0' && c <= '9'; }
// Letters of other alphabets are bytes above the plain ones.
bool spoken(char c) { return (c >= 'a' && c <= 'z') || figure(c) || (c & 0x80) != 0; }

// Everything else is one space.
std::string words_of(std::string_view s) {
  std::string out;
  bool gap = false;
  for (const char c : s) {
    if (!spoken(c)) {
      gap = !out.empty();
      continue;
    }
    if (gap) out += ' ';
    gap = false;
    out += c;
  }
  return out;
}

std::string_view longest_word(std::string_view words) {
  std::string_view best;
  while (!words.empty()) {
    const size_t end = std::min(words.find(' '), words.size());
    if (end > best.size()) best = words.substr(0, end);
    words.remove_prefix(std::min(end + 1, words.size()));
  }
  return best;
}

size_t letters(std::string_view s) {
  return static_cast<size_t>(
      std::count_if(s.begin(), s.end(), [](char c) { return (c & 0xC0) != 0x80; }));
}

std::string_view field(const Recording& r, RecordingField f) {
  const uint32_t from = f == 0 ? 0 : r.ends[static_cast<size_t>(f) - 1];
  return std::string_view(r.text).substr(from, r.ends[f] - from - 1);
}

constexpr uint16_t bit(RecordingField f) { return static_cast<uint16_t>(1u << f); }

}  // namespace

Versus::Versus(std::string a, std::string b) : a_(read(std::move(a))), b_(read(std::move(b))) {}

Versus::Name Versus::read(std::string plain) {
  Name n;
  n.words = words_of(plain);
  n.joined = n.words;
  std::erase(n.joined, ' ');
  n.is_short = letters(n.joined) <= 3;
  n.piece = n.words.empty() ? plain : std::string(longest_word(n.words));
  n.plain = std::move(plain);
  return n;
}

// 2: it is that name; 1: that is a part of it, long enough to mean something; 0: another's.
int Versus::stands_as(const Name& n, std::string_view name) {
  if (name == n.plain || (!n.words.empty() && words_of(name) == n.words)) return 2;
  return !n.is_short && name.find(n.plain) != std::string_view::npos ? 1 : 0;
}

// `text` as words: 2 when it says "a vs b" in whole words, 1 with more grown on, 0 not at all.
int Versus::called(const std::string& text, const Name& a, const Name& b) {
  if (a.words.empty() || b.words.empty()) return 0;
  int best = 0;
  for (const std::string* x : {&a.words, &a.joined})
    for (const std::string* y : {&b.words, &b.joined})
      for (const std::string_view by : {"vs", " vs ", "vs ", " vs", " v "}) {
        const std::string said = *x + std::string(by) + *y;
        for (size_t at = text.find(said); at != std::string::npos; at = text.find(said, at + 1)) {
          const size_t end = at + said.size();
          const char before = at == 0 ? ' ' : text[at - 1];
          const char after = end == text.size() ? ' ' : text[end];
          if (before == ' ' && after == ' ') return 2;
          // 99vsdr is another clan's.
          if (figure(before) && figure(said.front())) continue;
          if (figure(after) && figure(said.back())) continue;
          best = 1;
        }
      }
  return best;
}

Versus::Said Versus::said_by(const Recording& r) const {
  constexpr uint16_t kSides = bit(kFieldTeams) | bit(kFieldPlayers);
  const std::vector<MatchSide> sides = match_sides(r);
  const std::vector<std::string_view> names =
      sides.empty() ? std::vector<std::string_view>() : plain_names(r, kFieldPlayers);
  const auto stands = [&](const Name& n, const MatchSide& side) {
    int best = stands_as(n, side.plain);
    for (const int p : side.players)
      best = std::max(best, stands_as(n, names[static_cast<size_t>(p)]));
    return best;
  };
  std::vector<std::pair<int, int>> as;  // how each side stands for the one and for the other
  as.reserve(sides.size());
  for (const MatchSide& side : sides) as.emplace_back(stands(a_, side), stands(b_, side));
  int whole = 0;  // the weaker of the two, in the best pair of sides
  for (size_t i = 0; i < as.size(); i++)
    for (size_t k = 0; k < as.size(); k++)
      if (i != k) whole = std::max(whole, std::min(as[i].first, as[k].second));
  if (whole == 2) return {1, kSides};

  Said out;
  for (const RecordingField f : {kFieldName, kFieldFolder}) {
    const std::string text = words_of(field(r, f));
    const int said = std::max(called(text, a_, b_), called(text, b_, a_));
    if (said == 0) continue;
    const auto how = static_cast<uint8_t>(f == kFieldFolder ? 4 : said == 2 ? 2 : 3);
    if (out.how == 0 || how < out.how) out.how = how;
    out.fields |= bit(f);
  }
  if (out.how == 0 && whole == 1) out = {5, kSides};
  return out;
}

}  // namespace ge::replay
