// The recordings' rows, made: words folded to plain letters, a recording's fields written one after
// another, all rows' texts joined, and the five orders.
//
// ge:summary Recordings' words folded to plain letters, joined for the search, and put in order
// ge:keywords recording rows fold plain-letters accents orders date-words score-pairs
// ge:skill replay
// ge:test tests/replay_library_search_test.cpp
#include "replay/library_rows.hpp"

#include <algorithm>
#include <numeric>
#include <utility>

#include "replay/demo_name.hpp"

namespace ge::replay {

namespace {

// U+00C0 to U+017F without their accents; a dot: no letter of its own there, kept as it is.
constexpr std::string_view kLatin =
    "aaaaaa.ceeeeiiiidnooooo.ouuuuy..aaaaaa.ceeeeiiiidnooooo.ouuuuy.y"
    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiii..jjkk.lllllll"
    "lllnnnnnnnnnoooooo..rrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
static_assert(kLatin.size() == 0x180 - 0xC0);

// One character read off `s` at `i`, which moves past it; a stray byte is itself.
uint32_t next_char(std::string_view s, size_t& i) {
  const auto at = [&](size_t k) { return static_cast<unsigned char>(s[k]); };
  const uint32_t c = at(i++);
  const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
  if (more == 0 || i + static_cast<size_t>(more) > s.size()) return c;
  uint32_t out = c & (0x3Fu >> more);
  for (int k = 0; k < more; k++) {
    if ((at(i + static_cast<size_t>(k)) & 0xC0) != 0x80) return c;
    out = out << 6 | (at(i + static_cast<size_t>(k)) & 0x3F);
  }
  i += static_cast<size_t>(more);
  return out;
}

void put_char(std::string& out, uint32_t c) {
  if (c < 0x80) {
    out += static_cast<char>(c);
  } else if (c < 0x800) {
    out += static_cast<char>(0xC0 | c >> 6);
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else if (c < 0x10000) {
    out += static_cast<char>(0xE0 | c >> 12);
    out += static_cast<char>(0x80 | (c >> 6 & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | c >> 18);
    out += static_cast<char>(0x80 | (c >> 12 & 0x3F));
    out += static_cast<char>(0x80 | (c >> 6 & 0x3F));
    out += static_cast<char>(0x80 | (c & 0x3F));
  }
}

std::string two(int n) { return (n < 10 ? "0" : "") + std::to_string(n); }

// "2004-03-19 19 march 2004": both ways a date is asked for.
std::string date_words(const DemoClock& c) {
  constexpr std::string_view kMonths[] = {"january",   "february", "march",    "april",
                                          "may",       "june",     "july",     "august",
                                          "september", "october",  "november", "december"};
  const std::string year = std::to_string(c.year);
  return year + '-' + two(c.month) + '-' + two(c.day) + ' ' + std::to_string(c.day) + ' ' +
         std::string(kMonths[static_cast<size_t>(std::clamp(c.month, 1, 12) - 1)]) + ' ' + year;
}

// Each score between spaces, then each pair that is a result, both ways round: two teams', or the
// two players' of a duel.
void put_scores(const RecordingFacts& f, Recording& out) {
  std::vector<int32_t> sides, all;
  for (const RecordedTeam& t : f.teams)
    if (t.score != kNoFigure) sides.push_back(t.score);
  all = sides;
  std::vector<int32_t> played;
  for (const RecordedPlayer& p : f.players)
    if (!p.spectator && p.score != kNoFigure) played.push_back(p.score);
  all.insert(all.end(), played.begin(), played.end());
  if (sides.empty() && played.size() == 2) sides = played;
  out.text += ' ';
  for (const int32_t s : all) {
    out.text += std::to_string(s) + ' ';
    out.least = out.least == kNoFigure ? s : std::min(out.least, s);
    out.most = std::max(out.most, s);
  }
  for (size_t a = 0; a < sides.size() && sides.size() <= 8; a++)
    for (size_t b = 0; b < sides.size(); b++)
      if (a != b) out.text += std::to_string(sides[a]) + '-' + std::to_string(sides[b]) + ' ';
}

}  // namespace

std::string plain_letters(std::string_view utf8) {
  std::string out;
  out.reserve(utf8.size());
  for (size_t i = 0; i < utf8.size();) {
    uint32_t c = next_char(utf8, i);
    if (c < 0x80) {
      if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
      out += c < 0x20 || c == 0x7F ? ' ' : static_cast<char>(c);
      continue;
    }
    if (c == 0xDF) {
      out += "ss";
      continue;
    }
    if (c == 0xC6 || c == 0xE6) {
      out += "ae";
      continue;
    }
    if (c == 0x152 || c == 0x153) {
      out += "oe";
      continue;
    }
    if (c >= 0x300 && c < 0x370) continue;  // an accent sent after its letter
    if (c >= 0xC0 && c < 0x180 && kLatin[c - 0xC0] != '.') {
      out += kLatin[c - 0xC0];
      continue;
    }
    if ((c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)) c += 0x20;
    if (c >= 0x400 && c <= 0x40F) c += 0x50;
    put_char(out, c);
  }
  return out;
}

RecordingRef make_recording(RecordingFacts facts, const PlainName& plain, int64_t utc_offset_s) {
  auto out = std::make_shared<Recording>();
  const auto named = [&](const std::string& s) { return plain_letters(plain ? plain(s) : s); };
  std::string& text = out->text;
  const auto end = [&](RecordingField f) {
    text += '\0';
    out->ends[f] = static_cast<uint32_t>(text.size());
  };
  text += plain_letters(facts.name);
  end(kFieldName);
  text += plain_letters(facts.map);
  end(kFieldMap);
  text += plain_letters(facts.map_title);
  end(kFieldTitle);
  for (const RecordedPlayer& p : facts.players) text += named(p.name) + '\n';
  end(kFieldPlayers);
  std::vector<std::string> teams;
  const auto team = [&](const std::string& name) {
    std::string plain_name = named(name);
    if (plain_name.empty() || std::find(teams.begin(), teams.end(), plain_name) != teams.end())
      return;
    text += plain_name + '\n';
    teams.push_back(std::move(plain_name));
  };
  for (const RecordedTeam& t : facts.teams) team(t.name);
  for (const RecordedPlayer& p : facts.players) team(p.team);
  end(kFieldTeams);
  text += named(facts.server);
  end(kFieldServer);
  text += plain_letters(facts.mode);
  end(kFieldMode);
  text += date_words(demo_clock(facts.when_s(), utc_offset_s));
  end(kFieldDate);
  put_scores(facts, *out);
  end(kFieldScores);
  const int64_t local = facts.when_s() + utc_offset_s;
  out->day = (local >= 0 ? local : local - 86399) / 86400;
  out->facts = std::move(facts);
  return out;
}

std::shared_ptr<const RecordingRows> make_rows(std::vector<RecordingRef> list, uint64_t number) {
  auto out = std::make_shared<RecordingRows>();
  out->number = number;
  size_t bytes = 0;
  for (const RecordingRef& r : list) bytes += r->text.size();
  out->text.reserve(bytes);
  out->begin.reserve(list.size() + 1);
  for (const RecordingRef& r : list) {
    out->begin.push_back(static_cast<uint32_t>(out->text.size()));
    out->text += r->text;
  }
  out->begin.push_back(static_cast<uint32_t>(out->text.size()));
  for (const char c : out->text) out->often[static_cast<unsigned char>(c)]++;

  const auto field = [&](uint32_t row, RecordingField f) {
    const Recording& r = *list[row];
    const uint32_t from = f == 0 ? 0 : r.ends[static_cast<size_t>(f) - 1];
    return std::string_view(r.text).substr(from, r.ends[f] - from);
  };
  std::vector<uint32_t> by_name(list.size());
  std::iota(by_name.begin(), by_name.end(), 0u);
  std::stable_sort(by_name.begin(), by_name.end(), [&](uint32_t a, uint32_t b) {
    return field(a, kFieldName) < field(b, kFieldName);
  });
  // The others from there, so equals stand by name.
  const auto order = [&](RecordingOrder o, const auto& less) {
    std::vector<uint32_t>& to = out->orders[static_cast<size_t>(o) - 1];
    to = by_name;
    std::stable_sort(to.begin(), to.end(), less);
  };
  const auto by = [&](const auto& of) {
    return [&list, of](uint32_t a, uint32_t b) { return of(list[a]->facts) < of(list[b]->facts); };
  };
  order(kByDate, by([](const RecordingFacts& f) { return f.when_s(); }));
  order(kBySize, by([](const RecordingFacts& f) { return f.bytes; }));
  order(kByLength, by([](const RecordingFacts& f) { return f.duration_ms; }));
  order(kByMap, [&](uint32_t a, uint32_t b) { return field(a, kFieldMap) < field(b, kFieldMap); });
  out->orders[kByName - 1] = std::move(by_name);
  out->list = std::move(list);
  return out;
}

}  // namespace ge::replay
