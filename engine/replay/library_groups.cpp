// ge:summary Recordings of one match, and matches of one series, grouped over a list
// ge:keywords recording-groups copies duplicates series map-score best-of same-match two-sides
// ge:skill replay
// ge:test tests/replay_library_groups_test.cpp
#include "replay/library_groups.hpp"

#include <algorithm>
#include <string_view>
#include <tuple>

#include "replay/library_rows.hpp"

namespace ge::replay {

namespace {

constexpr int64_t kSameMatchS = int64_t{10} * 60;
constexpr int64_t kSeriesGapS = int64_t{45} * 60;
constexpr int64_t kOverlapS = 60;  // clocks and warm-ups; more, and one side was in two places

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
  }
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

RecordingGroups group_recordings(std::span<const std::shared_ptr<const Recording>> list) {
  RecordingGroups out;
  out.copies_of.assign(list.size(), -1);
  out.series_of.assign(list.size(), -1);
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
    }
    if (end - i > 1) {
      RecordingGroup g;
      g.rows.assign(order.begin() + static_cast<std::ptrdiff_t>(i),
                    order.begin() + static_cast<std::ptrdiff_t>(end));
      std::sort(g.rows.begin(), g.rows.end(),
                [&](uint32_t a, uint32_t b) { return better(at(a), at(b)); });
      for (const uint32_t row : g.rows) out.copies_of[row] = static_cast<int32_t>(out.all.size());
      out.all.push_back(std::move(g));
    }
    i = end;
  }

  // One recording a match, the best that says when.
  const size_t copies = out.all.size();
  order.clear();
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
