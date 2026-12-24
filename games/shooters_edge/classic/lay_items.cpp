// Items laid over a map that has none (lay_items.hpp).
//
// ge:summary The reachable places parted into even groups, a kind of item given to each
// ge:keywords lay_items laid-items groups middle spread reach way-memory
// ge:skill classic shooterbots
// ge:test tests/classic_lay_items_test.cpp
#include "shooters_edge/classic/lay_items.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "shooterbots/way.hpp"
#include "shooters_edge/classic/way_map.hpp"

namespace ge::classic {

namespace {

namespace sb = ge::shooterbots;
using ge::shooter::Vec3f;

constexpr float kUpCounts = 3;         // a unit up or down is as far as so many across
constexpr float kOffStarts = 96;       // no item nearer a start than this
constexpr float kFeetBelow = 24;       // a player's feet under his origin
constexpr int kRounds = 24;            // the groups' middles moved so many times at most
constexpr size_t kMostPlaces = 24000;  // of a wide map every so-many-th place speaks for the rest
constexpr uint16_t kNoGood =
    sb::kWaySteep | sb::kWayLow | sb::kWayWet | sb::kWayBurning | sb::kWayTight | sb::kWayBrink;

float apart(Vec3f a, Vec3f b) {
  const float x = a.x - b.x, y = a.y - b.y, z = (a.z - b.z) * kUpCounts;
  return x * x + y * y + z * z;
}

bool inside(Vec3f p, Vec3f lo, Vec3f hi, float by) {
  for (int k = 0; k < 3; ++k)
    if (p[k] < lo[k] - by || p[k] > hi[k] + by) return false;
  return true;
}

// Every place a player reaches from any of `starts`.
std::vector<Vec3f> reached(const WayMap& m, std::span<const Vec3f> starts) {
  sb::WayMemory memory(m.way.body);
  sb::WaySearch search(memory);
  const sb::WayLevel level = m.level();
  const sb::WayGoal nowhere = sb::way_to_spot({1e6f, 1e6f, 1e6f});
  for (const Vec3f& at : starts) {
    bool known = false;
    for (size_t i = 0; i < memory.size() && !known; ++i) {
      const sb::WayPlace& p = memory.place(int32_t(i));
      known = !p.is(sb::kWayGone) && apart(p.at, at) < 48 * 48;
    }
    if (!known) search.find(level, at, nowhere);
  }
  std::vector<Vec3f> out;
  for (size_t i = 0; i < memory.size(); ++i) {
    const sb::WayPlace& p = memory.place(int32_t(i));
    if ((p.marks & (kNoGood | sb::kWayGone)) != 0) continue;
    const bool near = std::any_of(starts.begin(), starts.end(), [&](Vec3f s) {
      return apart(p.at, s) < kOffStarts * kOffStarts;
    });
    const bool harmed = std::any_of(m.zones.begin(), m.zones.end(), [&](const sb::WayZone& z) {
      return z.kind == sb::WayZoneKind::risk && inside(p.at, z.lo, z.hi, 40);
    });
    if (!near && !harmed) out.push_back(p.at);
  }
  if (out.size() > kMostPlaces) {
    std::vector<Vec3f> thin;
    for (size_t i = 0; i < kMostPlaces; ++i) thin.push_back(out[i * out.size() / kMostPlaces]);
    out = std::move(thin);
  }
  return out;
}

size_t furthest(const std::vector<float>& nearest) {
  return size_t(std::max_element(nearest.begin(), nearest.end()) - nearest.begin());
}

// `count` of `places`, each the nearest to the middle of a group of near ones.
std::vector<Vec3f> spread(const std::vector<Vec3f>& places, size_t count) {
  // The first middles: each the place furthest from those before it.
  std::vector<Vec3f> middles{places.front()};
  std::vector<float> nearest(places.size(), std::numeric_limits<float>::max());
  while (middles.size() < count) {
    for (size_t i = 0; i < places.size(); ++i)
      nearest[i] = std::min(nearest[i], apart(places[i], middles.back()));
    middles.push_back(places[furthest(nearest)]);
  }
  for (int round = 0; round < kRounds; ++round) {
    std::vector<double> sum(count * 3, 0);
    std::vector<size_t> held(count, 0);
    std::vector<size_t> group(places.size(), 0);
    for (size_t i = 0; i < places.size(); ++i) {
      size_t best = 0;
      for (size_t k = 1; k < count; ++k)
        if (apart(places[i], middles[k]) < apart(places[i], middles[best])) best = k;
      group[i] = best;
      sum[best * 3] += double(places[i].x);
      sum[best * 3 + 1] += double(places[i].y);
      sum[best * 3 + 2] += double(places[i].z);
      held[best]++;
    }
    // Moved to the place of its own nearest the middle: a middle itself may lie in a wall.
    std::vector<Vec3f> now = middles;
    std::vector<float> off(count, std::numeric_limits<float>::max());
    for (size_t i = 0; i < places.size(); ++i) {
      const size_t k = group[i];
      const double n = double(held[k]);
      const Vec3f middle{float(sum[k * 3] / n), float(sum[k * 3 + 1] / n),
                         float(sum[k * 3 + 2] / n)};
      if (const float d = apart(places[i], middle); d < off[k]) {
        off[k] = d;
        now[k] = places[i];
      }
    }
    bool moved = false;
    for (size_t k = 0; k < count; ++k) moved = moved || apart(now[k], middles[k]) > 0;
    middles = std::move(now);
    if (!moved) break;
  }
  return middles;
}

}  // namespace

bool lay_items(const ge::brush::Map& map, std::span<const ItemKind> kinds,
               std::vector<LaidItem>& out, std::string& error) {
  out.clear();
  WayMap m;
  WayMapMode mode;
  mode.match = true;
  if (!way_map(map, sb::WayWalker{}, &m, &error, mode)) return false;
  std::vector<Vec3f> starts;
  for (const WayMap::Spot& s : m.spots)
    if (s.start)
      starts.push_back({(s.lo.x + s.hi.x) / 2, (s.lo.y + s.hi.y) / 2, s.lo.z + kFeetBelow + 0.5f});
  if (starts.empty()) {
    error = "the map has no start to reach anything from";
    return false;
  }
  const std::vector<Vec3f> places = reached(m, starts);
  if (places.size() < kinds.size()) {
    error = "a player reaches too few places on the map to lay " + std::to_string(kinds.size()) +
            " items";
    return false;
  }
  std::vector<Vec3f> free = spread(places, kinds.size());
  Vec3f middle;
  for (const Vec3f& p : free) middle = middle + p * (1.0f / float(free.size()));
  for (const ItemKind& kind : kinds) {
    size_t best = 0;
    float best_by = -1;
    for (size_t i = 0; i < free.size(); ++i) {
      // Against its own sort; the first of a sort goes to the middle of the map.
      float by = std::numeric_limits<float>::max();
      bool any = false;
      for (size_t k = 0; k < out.size(); ++k)
        if (kinds[k].sort == kind.sort) {
          by = std::min(by, apart(free[i], out[k].floor));
          any = true;
        }
      if (!any) by = 1e12f - apart(free[i], middle);
      if (by > best_by) best = i, best_by = by;
    }
    out.push_back({kind.class_name, free[best]});
    free.erase(free.begin() + ptrdiff_t(best));
  }
  for (LaidItem& item : out) item.floor.z -= kFeetBelow;
  return true;
}

}  // namespace ge::classic
