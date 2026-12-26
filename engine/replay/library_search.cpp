// The search, worked: the words split into terms, each term walked through the rows' joined text
// (or tested against a day or a score), and what is left handed out in order.
//
// ge:summary The recordings' search: words split into terms, each walked through the joined text
// ge:keywords demo search term parse date-range score-range joined-text
// ge:skill replay
// ge:test tests/replay_library_search_test.cpp
#include "replay/library_search.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstring>
#include <ctime>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#include "replay/demo_name.hpp"

namespace ge::replay {

namespace {

constexpr int64_t kNever = std::numeric_limits<int64_t>::max();
constexpr uint16_t bit(RecordingField f) { return static_cast<uint16_t>(1u << f); }
constexpr uint16_t kAnywhere = static_cast<uint16_t>(bit(kFieldScores) - 1);

// Found when any of its ways is.
struct Term {
  bool leave_out = false;
  uint16_t fields = 0;
  std::string text;          // in `fields`; empty: not looked for
  std::string result;        // " 30-12 " among the scores; empty: not looked for
  int64_t from = 0, to = 0;  // days, `to` past the last; equal: not looked for
  std::optional<int32_t> above, below;
};

struct Days {
  int64_t from, to;
};

std::optional<Days> day_or_span(std::string_view s, int64_t today) {
  if (s == "today") return Days{today, today + 1};
  if (s == "yesterday") return Days{today - 1, today};
  int part[3] = {0, 1, 1};
  int n = 0;
  const char* at = s.data();
  const char* const end = s.data() + s.size();
  while (n < 3) {
    const auto [next, bad] = std::from_chars(at, end, part[n]);
    if (bad != std::errc() || next == at || part[n] < 0) return std::nullopt;
    n++;
    at = next;
    if (at == end) break;
    if (n == 3 || *at++ != '-') return std::nullopt;
  }
  namespace ch = std::chrono;
  const ch::year_month_day first{ch::year(part[0]), ch::month(static_cast<unsigned>(part[1])),
                                 ch::day(static_cast<unsigned>(part[2]))};
  if (at != end || part[0] < 1970 || part[0] > 9999 || !first.ok()) return std::nullopt;
  const ch::sys_days begins = first;
  const ch::sys_days ends = n == 1   ? ch::sys_days(first + ch::years(1))
                            : n == 2 ? ch::sys_days(first + ch::months(1))
                                     : begins + ch::days(1);
  return Days{begins.time_since_epoch().count(), ends.time_since_epoch().count()};
}

std::optional<Days> date_range(std::string_view s, int64_t today) {
  const size_t dots = s.find("..");
  if (dots == std::string_view::npos) return day_or_span(s, today);
  const std::string_view a = s.substr(0, dots), b = s.substr(dots + 2);
  Days out{std::numeric_limits<int64_t>::min(), kNever};
  if (!a.empty()) {
    const auto d = day_or_span(a, today);
    if (!d) return std::nullopt;
    out.from = d->from;
  }
  if (!b.empty()) {
    const auto d = day_or_span(b, today);
    if (!d) return std::nullopt;
    out.to = d->to;
  }
  return out;
}

std::optional<int32_t> whole(std::string_view s) {
  int32_t n = 0;
  const auto [end, bad] = std::from_chars(s.data(), s.data() + s.size(), n);
  if (bad != std::errc() || end != s.data() + s.size()) return std::nullopt;
  return n;
}

// "30-12" or "30:12" as the scores' text has it.
std::string result_text(std::string_view s) {
  const size_t cut = s.find_first_of(":-", 1);
  if (s.empty() || cut == std::string_view::npos) return "";
  const auto a = whole(s.substr(0, cut)), b = whole(s.substr(cut + 1));
  if (!a || !b) return "";
  return ' ' + std::to_string(*a) + '-' + std::to_string(*b) + ' ';
}

void read_score(std::string_view s, Term& t) {
  t.result = result_text(s);
  if (!t.result.empty() || s.empty()) return;
  if (s[0] == '>' || s[0] == '<') {
    const auto n = whole(s.substr(1));
    if (!n) return;
    (s[0] == '>' ? t.above : t.below) = n;
    return;
  }
  // Said as it stands, it is no score of anyone's when it is no number.
  t.result = ' ' + std::string(s) + ' ';
}

struct Place {
  std::string_view word;
  uint16_t fields;
};
constexpr Place kPlaces[] = {{"name", bit(kFieldName)},
                             {"file", bit(kFieldName)},
                             {"map", bit(kFieldMap) | bit(kFieldTitle)},
                             {"title", bit(kFieldTitle)},
                             {"player", bit(kFieldPlayers)},
                             {"team", bit(kFieldTeams)},
                             {"server", bit(kFieldServer)},
                             {"mode", bit(kFieldMode)},
                             {"date", bit(kFieldDate)},
                             {"score", bit(kFieldScores)}};

std::vector<Term> read_words(std::string_view typed, int64_t today) {
  const std::string words = plain_letters(typed);
  std::vector<Term> out;
  for (size_t i = 0; i < words.size();) {
    if (words[i] == ' ') {
      i++;
      continue;
    }
    Term t;
    if (words[i] == '-') {
      t.leave_out = true;
      i++;
    }
    std::string word;
    size_t place_ends = std::string::npos;  // in `word`: its first colon outside quotes
    bool quoted = false, any_quote = false;
    for (; i < words.size() && (quoted || words[i] != ' '); i++) {
      if (words[i] == '"') {
        quoted = !quoted;
        any_quote = true;
        continue;
      }
      if (words[i] == ':' && !quoted && place_ends == std::string::npos) place_ends = word.size();
      word += words[i];
    }
    t.fields = kAnywhere;
    t.text = word;
    if (place_ends != std::string::npos) {
      for (const Place& p : kPlaces) {
        if (std::string_view(word).substr(0, place_ends) != p.word) continue;
        t.fields = p.fields;
        t.text = word.substr(place_ends + 1);
      }
    }
    if (t.text.empty()) continue;
    if (t.fields == bit(kFieldScores)) {
      const std::string asked = std::exchange(t.text, "");
      read_score(asked, t);
      if (t.result.empty() && !t.above && !t.below) continue;  // `score:>` and no number yet
    } else if (t.fields == bit(kFieldDate) || (t.fields == kAnywhere && !any_quote)) {
      if (t.fields == kAnywhere) t.result = result_text(t.text);
      const bool named = t.text == "today" || t.text == "yesterday";
      if (t.fields == bit(kFieldDate) || named) {
        if (const auto days = date_range(t.text, today)) {
          t.from = days->from;
          t.to = days->to;
          if (!named || t.fields != kAnywhere) t.text.clear();
        }
      }
    }
    out.push_back(std::move(t));
  }
  return out;
}

// Which rows still stand, and where their words were found.
struct Sieve {
  const RecordingRows& rows;
  std::vector<uint16_t> found;  // this term's
  std::vector<uint16_t> fields;
  std::vector<uint8_t> stands;
  size_t standing;

  explicit Sieve(const RecordingRows& r)
      : rows(r), found(r.size()), fields(r.size(), 0), stands(r.size(), 1), standing(r.size()) {}

  // Where `needle` is next, from `at` and before `end`; `end` when it is not. Looked for by its
  // rarest letter, `rare` letters in: most of the text is then passed by without a stop.
  size_t next(std::string_view needle, size_t rare, size_t at, size_t end) const {
    const char* const text = rows.text.data();
    while (at + needle.size() <= end) {
      const void* hit = std::memchr(text + at + rare, needle[rare], end - at - needle.size() + 1);
      if (hit == nullptr) break;
      at = static_cast<size_t>(static_cast<const char*>(hit) - text) - rare;
      if (std::memcmp(text + at, needle.data(), needle.size()) == 0) return at;
      at++;
    }
    return end;
  }

  void look_for(std::string_view needle, uint16_t in) {
    size_t rare = 0;
    for (size_t i = 1; i < needle.size(); i++)
      if (often(needle[i]) < often(needle[rare])) rare = i;
    // Few left: each by itself. Else all in one go.
    const bool few = standing * 8 < rows.size();
    for (size_t row = 0; row < rows.size(); row++) {
      if (few && stands[row] == 0) continue;
      const size_t end = few ? rows.begin[row + 1] : rows.text.size();
      size_t at = rows.begin[row];
      while ((at = next(needle, rare, at, end)) != end) {
        while (rows.begin[row + 1] <= at) row++;
        if (stands[row] == 0) {
          at = rows.begin[row + 1];
          continue;
        }
        const auto& ends = rows.list[row]->ends;
        const auto off = static_cast<uint32_t>(at) - rows.begin[row];
        size_t f = 0;
        while (ends[f] <= off) f++;
        if ((in >> f & 1) != 0) found[row] |= static_cast<uint16_t>(1u << f);
        at = size_t{rows.begin[row]} + ends[f];  // on to the row's next field
      }
      if (!few) break;
    }
  }

  uint32_t often(char c) const { return rows.often[static_cast<unsigned char>(c)]; }

  void hold_to(const Term& t) {
    std::fill(found.begin(), found.end(), uint16_t{0});
    if (!t.text.empty()) look_for(t.text, t.fields);
    if (!t.result.empty()) look_for(t.result, bit(kFieldScores));
    const bool days = t.from != t.to, figures = t.above || t.below;
    standing = 0;
    for (size_t i = 0; i < rows.size(); i++) {
      if (stands[i] == 0) continue;
      if (days || figures) {
        const Recording& r = *rows.list[i];
        if (days && r.day >= t.from && r.day < t.to) found[i] |= bit(kFieldDate);
        if (r.most != kNoFigure &&
            ((t.above && r.most > *t.above) || (t.below && r.least < *t.below)))
          found[i] |= bit(kFieldScores);
      }
      stands[i] = (found[i] != 0) != t.leave_out ? 1 : 0;
      standing += stands[i];
      fields[i] |= found[i];
    }
  }
};

}  // namespace

std::vector<RecordingHit> search_recordings(const RecordingRows& rows, std::string_view words,
                                            int order, int64_t today) {
  Sieve sieve(rows);
  for (const Term& t : read_words(words, today)) sieve.hold_to(t);
  const int by = std::clamp(order < 0 ? -order : order, 1, kRecordingOrders);
  const std::vector<uint32_t>& all = rows.orders[static_cast<size_t>(by) - 1];
  std::vector<RecordingHit> out;
  const auto take = [&](uint32_t row) {
    if (sieve.stands[row] != 0) out.push_back({row, sieve.fields[row]});
  };
  if (order < 0)
    std::for_each(all.rbegin(), all.rend(), take);
  else
    std::for_each(all.begin(), all.end(), take);
  return out;
}

int64_t player_today() {
  const auto now = static_cast<int64_t>(std::time(nullptr));
  return (now + local_utc_offset(now)) / 86400;
}

}  // namespace ge::replay
