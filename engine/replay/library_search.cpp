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
#include <cstring>
#include <ctime>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "core/search_words.hpp"
#include "replay/demo_name.hpp"
#include "replay/library_dates.hpp"
#include "replay/library_versus.hpp"

namespace ge::replay {

namespace {

constexpr uint16_t bit(RecordingField f) { return static_cast<uint16_t>(1u << f); }
constexpr uint16_t kAnywhere =
    static_cast<uint16_t>((bit(kFieldScores) - 1) | bit(kFieldTags) | bit(kFieldNote));

enum class Mark : uint8_t { none, favourite, unseen, started, watched, mine, won, lost, drew };

// Found when any of its ways is.
struct Term {
  bool leave_out = false;
  uint16_t fields = 0;
  std::vector<std::string> texts;  // each somewhere in `fields`; none: not looked for
  std::string result;              // " 30-12 " among the scores; empty: not looked for
  std::optional<AskedDate> date;
  std::optional<int32_t> above, below;
  Mark mark = Mark::none;
  std::optional<Versus> versus;  // then nothing above
};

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
                             {"event", bit(kFieldEvent)},
                             {"folder", bit(kFieldFolder)},
                             {"date", bit(kFieldDate)},
                             {"score", bit(kFieldScores)},
                             {"tag", bit(kFieldTags)},
                             {"note", bit(kFieldNote)}};

Mark mark_named(std::string_view s) {
  if (s == "fav" || s == "favourite" || s == "favorite") return Mark::favourite;
  if (s == "new") return Mark::unseen;
  if (s == "started") return Mark::started;
  if (s == "mine") return Mark::mine;
  if (s == "won") return Mark::won;
  if (s == "lost") return Mark::lost;
  if (s == "drawn" || s == "drew") return Mark::drew;
  return s == "watched" ? Mark::watched : Mark::none;
}

// The date `words[i]` begins (`text`, its place gone), with as many of the words after it as belong
// to it (`14 may 2022`). Those are looked for as text too, each by itself. How many it took.
size_t take_date(const std::vector<core::SearchWord>& words, size_t i, int64_t today, Term& t) {
  std::string all = t.texts[0];
  t.date = read_date(all, today);
  size_t took = 0;
  for (size_t k = 1; k <= 2 && i + k < words.size(); k++) {
    const core::SearchWord& next = words[i + k];
    if (next.leave_out || next.quoted || !next.place.empty()) break;
    all += ' ' + next.text;
    if (const auto date = read_date(all, today)) {
      t.date = date;
      took = k;
    }
  }
  for (size_t k = 1; k <= took; k++) t.texts.push_back(words[i + k].text);
  if (took > 0) t.result.clear();
  return took;
}

// Whether `words[i]`, the one after it and a third say `A vs B`.
bool says_versus(const std::vector<core::SearchWord>& words, size_t i) {
  if (i + 2 >= words.size()) return false;
  const core::SearchWord &a = words[i], &by = words[i + 1], &b = words[i + 2];
  const auto plain = [](const core::SearchWord& w) { return !w.leave_out && w.place.empty(); };
  return plain(a) && plain(b) && plain(by) && !by.quoted && (by.text == "vs" || by.text == "v");
}

// `named`: the player's names are known, so the bare word `mine` is his matches.
std::vector<Term> read_words(std::string_view typed, int64_t today, bool named) {
  std::vector<Term> out;
  std::vector<core::SearchWord> words = core::read_search_words(typed);
  for (size_t i = 0; i < words.size(); i++) {
    core::SearchWord& w = words[i];
    Term t;
    if (says_versus(words, i)) {
      t.versus.emplace(w.text, words[i + 2].text);
      out.push_back(std::move(t));
      i += 2;
      continue;
    }
    // `9 vs` and no more yet.
    if (i > 0 && i + 1 == words.size() && !w.quoted && w.whole == "vs") break;
    t.leave_out = w.leave_out;
    if (named && !w.quoted && w.place.empty() && w.text == "mine") w.place = "is";
    if (w.place == "is") {
      t.mark = mark_named(w.text);
      if (t.mark != Mark::none) out.push_back(std::move(t));  // else half typed
      continue;
    }
    t.fields = kAnywhere;
    std::string text = std::move(w.whole);
    for (const Place& p : kPlaces) {
      if (w.place != p.word) continue;
      t.fields = p.fields;
      text = std::move(w.text);
      break;
    }
    if (text.empty()) continue;
    if (t.fields == bit(kFieldScores)) {
      read_score(text, t);
      if (t.result.empty() && !t.above && !t.below) continue;  // `score:>` and no number yet
      out.push_back(std::move(t));
      continue;
    }
    if (t.fields == kAnywhere && !w.quoted) t.result = result_text(text);
    const bool a_date = t.fields == bit(kFieldDate);
    t.texts.push_back(std::move(text));
    if (a_date || (t.fields == kAnywhere && !w.quoted)) i += take_date(words, i, today, t);
    if (a_date && t.date) t.texts.clear();
    out.push_back(std::move(t));
  }
  return out;
}

// Which rows still stand, and where their words were found.
struct Sieve {
  const RecordingRows& rows;
  std::span<const RecordingMark* const> marks;  // one a row, or none at all
  std::span<const MatchResult> results;         // the same
  std::vector<uint16_t> found;                  // this term's
  std::vector<uint16_t> fields;
  std::vector<uint8_t> stands;
  std::vector<uint8_t> says;  // `RecordingHit::how`; empty: nobody asked for two sides
  size_t standing;

  Sieve(const RecordingRows& r, std::span<const RecordingMark* const> m,
        std::span<const MatchResult> how)
      : rows(r),
        marks(m),
        results(how),
        found(r.size()),
        fields(r.size(), 0),
        stands(r.size(), 1),
        standing(r.size()) {}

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

  void look_in_marks(std::string_view needle, uint16_t in) {
    for (size_t row = 0; row < marks.size(); row++) {
      const RecordingMark* m = marks[row];
      if (m == nullptr) continue;
      if ((in & bit(kFieldTags)) != 0 && m->plain_tags.find(needle) != std::string::npos)
        found[row] |= bit(kFieldTags);
      if ((in & bit(kFieldNote)) != 0 && m->plain_note.find(needle) != std::string::npos)
        found[row] |= bit(kFieldNote);
    }
  }

  void look_for_result(Mark asked) {
    for (size_t row = 0; row < results.size(); row++) {
      const MatchResult how = results[row];
      const bool holds = (asked == Mark::mine && how != MatchResult::not_mine) ||
                         (asked == Mark::won && how == MatchResult::won) ||
                         (asked == Mark::lost && how == MatchResult::lost) ||
                         (asked == Mark::drew && how == MatchResult::drew);
      if (holds) found[row] |= bit(kFieldPlayers);
    }
  }

  void look_for_mark(Mark asked) {
    if (asked >= Mark::mine) return look_for_result(asked);
    for (size_t row = 0; row < rows.size(); row++) {
      const RecordingMark* m = marks.empty() ? nullptr : marks[row];
      const bool seen = m != nullptr && m->seen_s != 0, done = m != nullptr && m->finished;
      const bool holds = (asked == Mark::unseen && !seen) || (asked == Mark::watched && done) ||
                         (asked == Mark::favourite && m != nullptr && m->favourite) ||
                         (asked == Mark::started && !done && m != nullptr && m->watched_ms > 0);
      if (holds) found[row] |= bit(kFieldMark);
    }
  }

  void look_for_text(const std::string& text, uint16_t in) {
    if ((in & (bit(kFieldCount) - 1)) != 0) look_for(text, in);
    look_in_marks(text, in);
  }

  // Every one of several texts, each wherever it is.
  void look_for_all(const Term& t) {
    std::vector<uint16_t> all;
    for (const std::string& text : t.texts) {
      std::fill(found.begin(), found.end(), uint16_t{0});
      look_for_text(text, t.fields);
      if (all.empty()) {
        all = found;
        continue;
      }
      for (size_t i = 0; i < all.size(); i++)
        all[i] = all[i] != 0 && found[i] != 0 ? all[i] | found[i] : 0;
    }
    found = std::move(all);
  }

  // Both names somewhere first, which most rows lack; then those rows by themselves.
  void hold_to(const Versus& v) {
    constexpr uint16_t kIn =
        bit(kFieldName) | bit(kFieldPlayers) | bit(kFieldTeams) | bit(kFieldFolder);
    for (const std::string_view rare : {v.rare_a(), v.rare_b()}) {
      std::fill(found.begin(), found.end(), uint16_t{0});
      look_for(rare, kIn);
      standing = 0;
      for (size_t i = 0; i < rows.size(); i++) {
        if (found[i] == 0) stands[i] = 0;
        standing += stands[i];
      }
    }
    says.resize(rows.size(), 0);
    standing = 0;
    for (size_t i = 0; i < rows.size(); i++) {
      if (stands[i] == 0) continue;
      const Versus::Said said = v.said_by(*rows.list[i]);
      stands[i] = said.how != 0 ? 1 : 0;
      standing += stands[i];
      says[i] = std::max(says[i], said.how);
      fields[i] |= said.fields;
    }
  }

  void hold_to(const Term& t) {
    if (t.versus) return hold_to(*t.versus);
    std::fill(found.begin(), found.end(), uint16_t{0});
    if (t.texts.size() > 1)
      look_for_all(t);
    else if (!t.texts.empty())
      look_for_text(t.texts[0], t.fields);
    if (t.mark != Mark::none) look_for_mark(t.mark);
    if (!t.result.empty()) look_for(t.result, bit(kFieldScores));
    const bool figures = t.above || t.below;
    standing = 0;
    for (size_t i = 0; i < rows.size(); i++) {
      if (stands[i] == 0) continue;
      if (t.date || figures) {
        const Recording& r = *rows.list[i];
        if (t.date && t.date->holds(r.day)) found[i] |= bit(kFieldDate);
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
                                            int order, int64_t today, const RecordingMarks* marks,
                                            const MyMatches* mine) {
  std::span<const RecordingMark* const> marked;
  if (marks != nullptr) marked = marks->over(rows);
  const bool named = mine != nullptr && !mine->names().empty();
  Sieve sieve(rows, marked, named ? mine->over(rows) : std::span<const MatchResult>());
  for (const Term& t : read_words(words, today, named)) sieve.hold_to(t);
  const int by = std::clamp(order < 0 ? -order : order, 1, kRecordingOrders);
  const bool by_marks = by > kRowOrders;
  const std::vector<uint32_t>& all = rows.orders[static_cast<size_t>(by_marks ? kByDate : by) - 1];
  std::vector<RecordingHit> out;
  for (const uint32_t row : all)
    if (sieve.stands[row] != 0)
      out.push_back({row, sieve.fields[row], sieve.says.empty() ? uint8_t{0} : sieve.says[row]});
  if (by_marks && !marked.empty()) {
    std::stable_sort(out.begin(), out.end(), [&](const RecordingHit& a, const RecordingHit& b) {
      const RecordingMark *x = marked[a.row], *y = marked[b.row];
      if (by == kByFavourite)
        return !(x != nullptr && x->favourite) && y != nullptr && y->favourite;
      return (x != nullptr ? x->seen_s : 0) < (y != nullptr ? y->seen_s : 0);
    });
  }
  if (order < 0) std::reverse(out.begin(), out.end());
  if (!sieve.says.empty())
    std::stable_sort(out.begin(), out.end(),
                     [](const RecordingHit& a, const RecordingHit& b) { return a.how < b.how; });
  return out;
}

bool stands_before(const Recording& a, const Recording& b, int order, const RecordingMark* of_a,
                   const RecordingMark* of_b) {
  const bool turned = order < 0;
  const Recording &x = turned ? b : a, &y = turned ? a : b;
  const auto text = [](const Recording& r, RecordingField f) {
    const uint32_t from = f == 0 ? 0 : r.ends[static_cast<size_t>(f) - 1];
    return std::string_view(r.text).substr(from, r.ends[f] - from);
  };
  switch (turned ? -order : order) {
    case kByName:
      return text(x, kFieldName) < text(y, kFieldName);
    case kByMap:
      return text(x, kFieldMap) < text(y, kFieldMap);
    case kBySize:
      return x.facts.bytes < y.facts.bytes;
    case kByLength:
      return x.facts.duration_ms < y.facts.duration_ms;
    case kBySeen:
    case kByFavourite: {
      const bool favourites = order == kByFavourite || order == -kByFavourite;
      const auto rank = [&](const RecordingMark* m) {
        return m == nullptr ? int64_t{0} : favourites ? int64_t{m->favourite} : m->seen_s;
      };
      const int64_t p = rank(turned ? of_b : of_a), q = rank(turned ? of_a : of_b);
      return p != q ? p < q : x.facts.when_s() < y.facts.when_s();
    }
    default:
      return x.facts.when_s() < y.facts.when_s();
  }
}

int64_t player_today() {
  const auto now = static_cast<int64_t>(std::time(nullptr));
  return (now + local_utc_offset(now)) / 86400;
}

}  // namespace ge::replay
