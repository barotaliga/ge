// The roster over a recording (roster_layout.hpp): the pattern read into pieces, the heading and
// the seats' lines filled from them, names made plain, and the seat to watch found by text.
//
// ge:summary Roster over a recording: pattern reader, lines, plain names, watch by name
// ge:keywords replay roster pattern field width heading plain_name seat_by_text
// ge:skill replay
// ge:test tests/replay_roster_layout_test.cpp
#include "replay/roster_layout.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <utility>

namespace ge::replay {

namespace {

struct FieldWord {
  char letter;
  std::string_view word;
};

constexpr std::array<FieldWord, 10> kFieldWords{{
    {'n', "Nick"},
    {'h', "Health"},
    {'a', "Armor"},
    {'f', "Frags"},
    {'l', "Location"},
    {'w', "Cur.Weap."},
    {'W', "Best Weap."},
    {'v', "Value"},
    {'P', "Ping"},
    {'p', "Powerup"},
}};

const FieldWord* word_entry(char letter) {
  const auto it = std::find_if(kFieldWords.begin(), kFieldWords.end(),
                               [letter](const FieldWord& f) { return f.letter == letter; });
  return it == kFieldWords.end() ? nullptr : &*it;
}

bool is_digit(char c) { return c >= '0' && c <= '9'; }

// Text widened to `least` with spaces on the chosen side.
std::string widened(std::string text, int least, bool pad_right) {
  const auto room = static_cast<std::size_t>(std::max(least, 0));
  if (text.size() >= room) return text;
  const std::string spaces(room - text.size(), ' ');
  return pad_right ? text + spaces : spaces + text;
}

// One line from the pieces, each field's text asked of `field`.
template <typename Field>
std::string filled(std::span<const PatternPiece> pattern, Field&& field) {
  std::string line;
  for (const PatternPiece& piece : pattern) {
    if (piece.letter == 0) {
      line.append(piece.text);
    } else {
      line.append(widened(field(piece.letter), piece.least, piece.pad_right));
    }
  }
  return line;
}

bool playing(const RosterSeat& s) { return !s.watcher && !s.name.empty(); }

bool is_hex(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

// How many characters a colour mark at `at` spans (0: none there).
std::size_t mark_length(std::string_view s, std::size_t at) {
  if (s[at] != '&' || at + 1 >= s.size()) return 0;
  if (s[at + 1] == 'r') return 2;
  if (s[at + 1] != 'c' || at + 5 > s.size()) return 0;
  const bool hex = is_hex(s[at + 2]) && is_hex(s[at + 3]) && is_hex(s[at + 4]);
  return hex ? 5 : 0;
}

char plain_char(char c) {
  constexpr std::string_view kSeparators = " /\\\";\n\r";
  if (kSeparators.find(c) != std::string_view::npos) return '_';
  if (c >= 'A' && c <= 'Z') return static_cast<char>(c - 'A' + 'a');
  return c;
}

}  // namespace

std::vector<PatternPiece> read_pattern(std::string_view pattern) {
  std::vector<PatternPiece> pieces;
  std::size_t at = 0;
  while (at < pattern.size()) {
    const std::size_t mark = pattern.find('%', at);
    if (mark != at) {
      PatternPiece plain;
      plain.text = std::string(pattern.substr(at, mark - at));
      pieces.push_back(std::move(plain));
      if (mark == std::string_view::npos) break;
    }
    std::size_t look = mark + 1;
    PatternPiece field;
    if (look < pattern.size() && pattern[look] == '-') {
      field.pad_right = true;
      ++look;
    }
    for (; look < pattern.size() && is_digit(pattern[look]); ++look) {
      field.least = field.least * 10 + (pattern[look] - '0');
    }
    if (look >= pattern.size()) break;  // cut short: the line ends here
    if (word_entry(pattern[look]) != nullptr) {
      field.letter = pattern[look];
      pieces.push_back(std::move(field));
    }
    at = look + 1;
  }
  return pieces;
}

std::string_view heading_word(char letter) {
  const FieldWord* entry = word_entry(letter);
  return entry == nullptr ? std::string_view{} : entry->word;
}

std::vector<RosterLine> roster_lines(std::span<const PatternPiece> pattern, bool with_heading,
                                     RosterMoment moment, std::span<const RosterSeat> seats,
                                     const FieldValue& value) {
  std::vector<RosterLine> lines;
  if (moment != RosterMoment::in_play) return lines;
  if (with_heading) {
    RosterLine top;
    top.heading = true;
    top.text = filled(pattern, [](char letter) { return std::string(heading_word(letter)); });
    lines.push_back(std::move(top));
  }
  const int count = static_cast<int>(std::min<std::size_t>(seats.size(), 32));
  for (int seat = 0; seat < count; ++seat) {
    if (!playing(seats[static_cast<std::size_t>(seat)])) continue;
    RosterLine row;
    row.text = filled(pattern, [&](char letter) { return value(seat, letter); });
    lines.push_back(std::move(row));
  }
  return lines;
}

std::string plain_name(std::string_view shown) {
  std::string low(shown);
  for (char& c : low) c = static_cast<char>(static_cast<unsigned char>(c) & 0x7f);
  std::string out;
  out.reserve(low.size());
  std::size_t at = 0;
  while (at < low.size()) {
    const std::size_t skip = mark_length(low, at);
    if (skip > 0) {
      at += skip;
      continue;
    }
    out.push_back(plain_char(low[at]));
    ++at;
  }
  const std::size_t first = out.find_first_not_of('_');
  if (first == std::string::npos) return {};
  const std::size_t last = out.find_last_not_of('_');
  return out.substr(first, last - first + 1);
}

std::optional<int> seat_by_text(std::string_view wanted, std::span<const RosterSeat> seats) {
  if (wanted.empty()) return std::nullopt;
  struct Hit {
    std::size_t offset;
    int seat;
  };
  std::vector<Hit> hits;
  for (std::size_t seat = 0; seat < seats.size(); ++seat) {
    if (!playing(seats[seat])) continue;
    const std::size_t found = plain_name(seats[seat].name).find(wanted);
    if (found != std::string::npos) hits.push_back({found, static_cast<int>(seat)});
  }
  if (hits.empty()) return std::nullopt;
  // The first smallest offset: hits are in seat order, so a tie keeps the lower seat.
  return std::ranges::min_element(hits, {}, &Hit::offset)->seat;
}

}  // namespace ge::replay
