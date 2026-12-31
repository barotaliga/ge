// ge:summary Recordings of one match, and matches of one series, grouped over a list
// ge:keywords recording-groups copies duplicates series map-score best-of same-match two-sides
// ge:skill replay
// ge:test tests/replay_library_groups_test.cpp
#include "replay/library_groups.hpp"

#include <algorithm>
#include <iterator>
#include <numeric>
#include <string_view>
#include <tuple>

#include "replay/library_rows.hpp"

namespace ge::replay {

namespace {

constexpr int64_t kSameMatchS = int64_t{10} * 60;
constexpr int64_t kSeriesGapS = int64_t{45} * 60;
constexpr int64_t kOverlapS = 60;  // clocks and warm-ups; more, and one side was in two places
constexpr int64_t kSameTimeS = 60;

// Never 0, which says nothing is known.
uint64_t hash_of(std::string_view s) {
  uint64_t h = 1469598103934665603u;
  for (const char c : s) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211u;
  return h == 0 ? 1 : h;
}

// One alone may have changed sides or stood in, but not everybody: two teams may be called red and
// blue in every match there is.
bool share_a_player(const Recording& a, const Recording& b) {
  const std::vector<std::string_view> x = plain_names(a, kFieldPlayers);
  const std::vector<std::string_view> y = plain_names(b, kFieldPlayers);
  return x.empty() || y.empty() || std::any_of(x.begin(), x.end(), [&](std::string_view n) {
           return std::find(y.begin(), y.end(), n) != y.end();
         });
}

int64_t start_of(const Recording& r) { return r.facts.start_s; }
int64_t end_of(const Recording& r) {
  return r.facts.start_s + std::max<int64_t>(0, r.facts.duration_ms) / 1000;
}

bool better(const Recording& a, const Recording& b) {
  const RecordingFacts &x = a.facts, &y = b.facts;
  return std::tuple(!x.recorder.empty(), -static_cast<int64_t>(x.bytes), std::string_view(x.path)) <
         std::tuple(!y.recorder.empty(), -static_cast<int64_t>(y.bytes), std::string_view(y.path));
}

bool says_when(const Recording& r) { return start_of(r) != 0 && r.facts.duration_ms > 0; }

bool same_time(const Recording& a, const Recording& b) {
  const int64_t over = std::min(end_of(a), end_of(b)) - std::max(start_of(a), start_of(b));
  const int64_t shorter = std::min(end_of(a) - start_of(a), end_of(b) - start_of(b));
  return over >= kSameTimeS || (over > 0 && over * 2 > shorter);
}

// One who came late or left early may be missing from one of the two; a duel has both.
bool same_people(const std::vector<uint64_t>& a, const std::vector<uint64_t>& b) {
  if (a.empty() || b.empty()) return false;
  std::vector<uint64_t> both;
  std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(both));
  const size_t fewer = std::min(a.size(), b.size()), more = std::max(a.size(), b.size());
  return more <= 2 ? both.size() == more : both.size() * 2 > fewer;
}

// Two that no third can join: one pair of eyes was not in two matches at once.
bool parted(const Recording& a, const Recording& b) {
  return a.key.recorder == b.key.recorder && says_when(a) && says_when(b) && !same_time(a, b);
}

// Which recordings are one match, put together a pair at a time.
class Copies {
 public:
  explicit Copies(size_t count) : root_(count), rows_(count) {
    std::iota(root_.begin(), root_.end(), 0u);
    for (uint32_t row = 0; row < count; row++) rows_[row] = {row};
  }
  void join(uint32_t a, uint32_t b) {
    a = root_[a];
    b = root_[b];
    if (a == b) return;
    for (const uint32_t row : rows_[b]) root_[row] = a;
    rows_[a].insert(rows_[a].end(), rows_[b].begin(), rows_[b].end());
    rows_[b].clear();
  }
  const std::vector<uint32_t>& with(uint32_t row) const { return rows_[root_[row]]; }
  // By their first row; one alone is none.
  std::vector<std::vector<uint32_t>> groups() const {
    std::vector<std::vector<uint32_t>> out;
    std::vector<bool> told(root_.size());
    for (const uint32_t root : root_) {
      if (rows_[root].size() > 1 && !told[root]) out.push_back(rows_[root]);
      told[root] = true;
    }
    return out;
  }

 private:
  std::vector<uint32_t> root_;
  std::vector<std::vector<uint32_t>> rows_;  // at its root's place
};

using List = std::span<const std::shared_ptr<const Recording>>;

void join_by_score(List list, Copies& copies) {
  const auto at = [&](uint32_t row) -> const Recording& { return *list[row]; };
  std::vector<uint32_t> order;
  for (uint32_t row = 0; row < list.size(); row++)
    if (at(row).key.match != 0) order.push_back(row);
  std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
    return std::tuple(at(a).key.match, start_of(at(a)), a) <
           std::tuple(at(b).key.match, start_of(at(b)), b);
  });
  for (size_t i = 0; i < order.size();) {
    // Those that do not say when come first, and go with the first that does.
    size_t end = i + 1;
    int64_t from = start_of(at(order[i]));
    for (; end < order.size() && at(order[end]).key.match == at(order[i]).key.match; end++) {
      const int64_t start = start_of(at(order[end]));
      if (from == 0) from = start;
      if (start - from > kSameMatchS) break;
      copies.join(order[i], order[end]);
    }
    i = end;
  }
}

void join_by_time(List list, Copies& copies) {
  const auto at = [&](uint32_t row) -> const Recording& { return *list[row]; };
  std::vector<uint32_t> order;
  for (uint32_t row = 0; row < list.size(); row++)
    if (at(row).key.map != 0 && !at(row).key.players.empty() && says_when(at(row)))
      order.push_back(row);
  std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
    return std::tuple(at(a).key.map, start_of(at(a)), a) <
           std::tuple(at(b).key.map, start_of(at(b)), b);
  });
  std::vector<uint32_t> running;  // begun on this map before the one looked at, and not over
  for (const uint32_t row : order) {
    const Recording& now = at(row);
    std::erase_if(running, [&](uint32_t r) {
      return at(r).key.map != now.key.map || end_of(at(r)) <= start_of(now);
    });
    for (const uint32_t other : running) {
      if (!same_time(at(other), now) || !same_people(at(other).key.players, now.key.players))
        continue;
      const std::vector<uint32_t>&theirs = copies.with(other), &his = copies.with(row);
      const bool never = std::any_of(theirs.begin(), theirs.end(), [&](uint32_t a) {
        return std::any_of(his.begin(), his.end(),
                           [&](uint32_t b) { return parted(at(a), at(b)); });
      });
      if (!never) copies.join(other, row);
    }
    running.push_back(row);
  }
}

}  // namespace

MatchKey match_key(const Recording& r) {
  MatchKey key;
  const RecordingFacts& f = r.facts;
  const std::vector<MatchSide> sides = match_sides(r);
  std::vector<std::string> said;
  const std::vector<std::string_view> names = plain_names(r, kFieldPlayers);
  bool scored = false;
  for (size_t i = 0; i < f.players.size() && i < names.size(); i++) {
    const RecordedPlayer& p = f.players[i];
    if (p.spectator) continue;
    scored = scored || p.score != kNoFigure;
    said.push_back(std::string(names[i]) + '\n' + std::to_string(p.score));
    key.players.push_back(hash_of(names[i]));
  }
  std::sort(key.players.begin(), key.players.end());
  if (!f.map.empty()) key.map = hash_of(plain_letters(f.map));
  if (!r.recorder.empty()) key.recorder = hash_of(r.recorder);
  for (const MatchSide& s : sides) scored = scored || s.score != kNoFigure;
  if (!f.map.empty() && scored && !said.empty()) {
    std::sort(said.begin(), said.end());
    std::string all = plain_letters(f.map) + '\n' + plain_letters(f.mode) + '\n';
    for (const std::string& s : said) all += s + '\n';
    for (const RecordedTeam& t : f.teams) all += std::to_string(t.score) + '\n';
    key.match = hash_of(all);
  }
  if (sides.size() != 2 || sides[0].plain == sides[1].plain) return key;
  const size_t first = sides[0].plain < sides[1].plain ? 0 : 1;
  const MatchSide &a = sides[first], &b = sides[1 - first];
  key.sides = hash_of(a.plain + '\n' + b.plain);
  key.named = {a.name, b.name};
  if (a.score != kNoFigure && b.score != kNoFigure && a.score != b.score)
    key.ahead = a.score > b.score ? 0 : 1;
  return key;
}

RecordingGroups group_recordings(List list) {
  RecordingGroups out;
  out.copies_of.assign(list.size(), -1);
  out.series_of.assign(list.size(), -1);
  const auto at = [&](uint32_t row) -> const Recording& { return *list[row]; };

  Copies together(list.size());
  join_by_score(list, together);
  join_by_time(list, together);
  for (std::vector<uint32_t>& rows : together.groups()) {
    std::sort(rows.begin(), rows.end(),
              [&](uint32_t a, uint32_t b) { return better(at(a), at(b)); });
    for (const uint32_t row : rows) out.copies_of[row] = static_cast<int32_t>(out.all.size());
    out.all.emplace_back().rows = std::move(rows);
  }

  // One recording a match, the best that says when.
  const size_t copies = out.all.size();
  std::vector<uint32_t> order;
  for (uint32_t row = 0; row < list.size(); row++)
    if (out.copies_of[row] < 0 && at(row).key.sides != 0 && start_of(at(row)) != 0)
      order.push_back(row);
  for (size_t g = 0; g < copies; g++)
    for (const uint32_t row : out.all[g].rows)
      if (at(row).key.sides != 0 && start_of(at(row)) != 0) {
        order.push_back(row);
        break;
      }
  std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
    return std::tuple(at(a).key.sides, start_of(at(a)), a) <
           std::tuple(at(b).key.sides, start_of(at(b)), b);
  });
  for (size_t i = 0; i < order.size();) {
    size_t end = i + 1;
    for (; end < order.size(); end++) {
      const Recording &last = at(order[end - 1]), &next = at(order[end]);
      const int64_t gap = start_of(next) - end_of(last);
      if (next.key.sides != last.key.sides || gap > kSeriesGapS || gap < -kOverlapS ||
          !share_a_player(last, next))
        break;
    }
    if (end - i > 1) {
      RecordingGroup g;
      g.kind = GroupKind::series;
      g.sides = at(order[i]).key.named;
      for (; i < end; i++) {
        const uint32_t row = order[i];
        g.rows.push_back(row);
        if (const int32_t won = at(row).key.ahead; won >= 0) g.won[static_cast<size_t>(won)]++;
        const auto place = static_cast<int32_t>(out.all.size());
        out.series_of[row] = place;
        if (const int32_t c = out.copies_of[row]; c >= 0)
          for (const uint32_t other : out.all[static_cast<size_t>(c)].rows)
            out.series_of[other] = place;
      }
      out.all.push_back(std::move(g));
    }
    i = end;
  }
  return out;
}

}  // namespace ge::replay
