// The chain of telling events two views share (sync_events.hpp).
//
// ge:summary Replay sync: telling events paired, the longest chain of them, the moments counted
// ge:keywords replay-merge sync events telling chain longest offset moments same-match
// ge:skill replay
// ge:test tests/replay_sync_test.cpp
#include "replay/sync_events.hpp"

#include <algorithm>
#include <cstddef>

namespace ge::replay {

namespace {

constexpr int64_t kMomentMs = 1000;

bool has(const std::vector<uint64_t>& keys, uint64_t key) {
  return std::binary_search(keys.begin(), keys.end(), key);
}

int count_moments(std::vector<int64_t>& at) {
  for (int64_t& t : at) t = t >= 0 ? t / kMomentMs : -1 - (-1 - t) / kMomentMs;
  std::sort(at.begin(), at.end());
  return static_cast<int>(std::unique(at.begin(), at.end()) - at.begin());
}

// The moments of a view's telling events in [from, to]. A key the other view shows several times
// is left out: nothing says which of them this one is.
int moments_in(const Telling& t, const Telling& other, int64_t from, int64_t to) {
  std::vector<int64_t> at;
  for (const SyncEvent& e : t.once)
    if (e.local_ms >= from && e.local_ms <= to && !has(other.often, e.key))
      at.push_back(e.local_ms);
  return count_moments(at);
}

std::vector<Shared> shared(const Telling& my, const Telling& their) {
  std::vector<Shared> pairs;
  for (size_t i = 0, j = 0; i < my.once.size() && j < their.once.size();) {
    if (my.once[i].key < their.once[j].key)
      i++;
    else if (their.once[j].key < my.once[i].key)
      j++;
    else
      pairs.push_back({my.once[i++].local_ms, their.once[j++].local_ms});
  }
  std::sort(pairs.begin(), pairs.end(), [](const Shared& a, const Shared& b) {
    return a.mine_ms != b.mine_ms ? a.mine_ms < b.mine_ms : a.theirs_ms < b.theirs_ms;
  });
  return pairs;
}

}  // namespace

Telling telling(const ViewTimeline& v) {
  std::vector<SyncEvent> all = v.events;
  std::sort(all.begin(), all.end(), [](const SyncEvent& a, const SyncEvent& b) {
    return a.key != b.key ? a.key < b.key : a.local_ms < b.local_ms;
  });
  Telling t;
  for (size_t i = 0; i < all.size();) {
    size_t n = i;
    while (n < all.size() && all[n].key == all[i].key) n++;
    if (n - i == 1)
      t.once.push_back(all[i]);
    else
      t.often.push_back(all[i].key);
    i = n;
  }
  return t;
}

Chain follow(const ViewTimeline& mine, const Telling& my, const ViewTimeline& theirs,
             const Telling& their, int64_t bin_ms) {
  Chain c;
  const std::vector<Shared> p = shared(my, their);
  if (p.empty()) return c;
  // The longest chain ending at each pair, and the pair before it in that chain.
  std::vector<int> length(p.size(), 1);
  std::vector<size_t> before(p.size(), p.size());
  size_t last = 0;
  for (size_t i = 0; i < p.size(); i++) {
    for (size_t j = 0; j < i; j++) {
      if (length[j] < length[i]) continue;
      const int64_t moved = (p[i].theirs_ms - p[i].mine_ms) - (p[j].theirs_ms - p[j].mine_ms);
      const double room = static_cast<double>(bin_ms) +
                          kClockPull * static_cast<double>(p[i].mine_ms - p[j].mine_ms);
      if (static_cast<double>(moved < 0 ? -moved : moved) > room) continue;
      length[i] = length[j] + 1;
      before[i] = j;
    }
    if (length[i] > length[last]) last = i;
  }
  for (size_t i = last; i < p.size(); i = before[i]) c.events.push_back(p[i]);
  std::reverse(c.events.begin(), c.events.end());

  std::vector<int64_t> at;
  at.reserve(c.events.size());
  for (const Shared& e : c.events) at.push_back(e.mine_ms);
  c.moments = count_moments(at);
  // The stretch both cover, by the offsets at the chain's ends.
  const int64_t begin = c.events.front().theirs_ms - c.events.front().mine_ms;
  const int64_t end = c.events.back().theirs_ms - c.events.back().mine_ms;
  const int64_t from = std::max(mine.start_ms, theirs.start_ms - begin) - bin_ms;
  const int64_t to = std::min(mine.end_ms, theirs.end_ms - end) + bin_ms;
  c.needed =
      std::min(moments_in(my, their, from, to), moments_in(their, my, from + begin, to + end));
  return c;
}

Chain hold(const ViewTimeline& mine, const Telling& my, const ViewSync& me,
           const ViewTimeline& theirs, const Telling& their, const ViewSync& them) {
  Chain c;
  std::vector<int64_t> at;
  for (const Shared& e : shared(my, their)) {
    const int64_t apart = to_timeline(me, e.mine_ms) - to_timeline(them, e.theirs_ms);
    if (apart > kMomentMs || apart < -kMomentMs) continue;
    c.events.push_back(e);
    at.push_back(e.mine_ms);
  }
  c.moments = count_moments(at);
  const int64_t from = std::max(to_timeline(me, mine.start_ms), to_timeline(them, theirs.start_ms));
  const int64_t to = std::min(to_timeline(me, mine.end_ms), to_timeline(them, theirs.end_ms));
  if (from < to)
    c.needed = std::min(moments_in(my, their, to_local(me, from), to_local(me, to)),
                        moments_in(their, my, to_local(them, from), to_local(them, to)));
  return c;
}

}  // namespace ge::replay
