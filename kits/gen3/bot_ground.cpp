// Ground asked of the world (bot_ground.hpp).
//
// ge:summary Marked ground tested with a body, the way beside a wall, places under and round things
// ge:keywords bot-map marked-ground wall-look way-beside-wall place-under places-in-box
// ge:skill gen3 bots
// ge:test tests/gen3_bot_ground_test.cpp
#include "gen3/bot_ground.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <utility>

#include "gen3/aas_sample.hpp"

namespace ge::gen3 {

namespace {

bool walks_out(const Aas& aas, int32_t area) {
  return area > 0 && static_cast<size_t>(area) < aas.settings.size() &&
         aas.settings[static_cast<size_t>(area)].way_count > 0;
}

// Where marked ground is asked at: its own middle, or that of its ways when it has no end.
sh::Vec3f probe_of(const AasArea& area, const BotAreaSpread& ways, float lift) {
  if (length(area.maxs - area.mins) < kBotEndless) return area.center;
  return (ways.mins + ways.maxs) * 0.5f + sh::Vec3f{0, 0, lift};
}

// A wall's own frame on the flat: `across` it, its thin way, and `along` it.
struct WallFrame {
  bool x_across = false;
  float across(sh::Vec3f p) const { return x_across ? p.x : p.y; }
  float along(sh::Vec3f p) const { return x_across ? p.y : p.x; }
  sh::Vec3f place(float across, float along, float z) const {
    return x_across ? sh::Vec3f{across, along, z} : sh::Vec3f{along, across, z};
  }
};

// Where a body let go at `top` comes to rest, if it does so on ground a bot can walk out of.
std::optional<BotPlace> let_down(const Aas& aas, sh::Vec3f top, const BotPlaceAsk& ask) {
  const AasHit fall =
      aas_trace(aas, top, top - sh::Vec3f{0, 0, ask.drop}, ask.presence, nullptr, -1);
  BotPlace place{.area = fall.last_area, .at = fall.end};
  if (place.area == 0) place.area = aas_area_at(aas, fall.end);
  const bool rests = !fall.start_solid && fall.fraction < 1 && aas_area_at(aas, top) != 0;
  return rests && walks_out(aas, place.area) ? std::optional(place) : std::nullopt;
}

}  // namespace

BotMarkedGround bot_marked_ground(const Aas& aas, float lift) {
  BotMarkedGround ground;
  const int32_t mark = aas_marks(aas.version).mover;
  const auto count = static_cast<int32_t>(aas.areas.size());
  for (int32_t a = 1; a < count; ++a)
    if (walks_out(aas, a) && (aas.settings[static_cast<size_t>(a)].contents & mark) != 0)
      ground.areas.push_back(a);
  const std::vector<BotAreaSpread> ways = bot_area_spread(aas);
  std::transform(ground.areas.begin(), ground.areas.end(), std::back_inserter(ground.probes),
                 [&](int32_t a) {
                   const auto n = static_cast<size_t>(a);
                   return probe_of(aas.areas[n], ways[n], lift);
                 });
  ground.filled.assign(ground.areas.size(), 0);
  return ground;
}

int32_t bot_ground_look(BotMarkedGround& ground, BotWalls& walls, AasRoutes& routes, sh::Vec3f half,
                        const BotStands& stands) {
  // The world first, whole; the routes after, so an answer of one is never asked of the other.
  const std::vector<uint8_t> before = ground.filled;
  std::transform(ground.probes.begin(), ground.probes.end(), ground.filled.begin(),
                 [&](sh::Vec3f p) { return stands(p - half, p + half) ? 1 : 0; });
  int32_t changed = 0;
  for (size_t n = 0; n < before.size(); ++n) {
    const int32_t more = ground.filled[n] - before[n];
    if (more == 0) continue;
    bot_hold_area(walls, routes, ground.areas[n], more);
    ++(more > 0 ? ground.fills : ground.clears);
    ++changed;
  }
  return changed;
}

std::optional<BotBeside> bot_way_beside(const BotBesideAsk& ask, const BotPasses& passes) {
  const sh::Vec3f thick = ask.wall_maxs - ask.wall_mins;
  const WallFrame wall{.x_across = thick.x < thick.y};
  const float middle = wall.across(ask.wall_mins + ask.wall_maxs) * 0.5f;
  // To its own side of the wall; the other side is as far off, the other way.
  float out = wall.across(thick) * 0.5f + ask.off;
  if (wall.across(ask.at) < middle) out = -out;
  const auto pair_at = [&](float along) {
    return BotBeside{.near = wall.place(middle + out, along, ask.at.z),
                     .far = wall.place(middle - out, along, ask.at.z)};
  };
  int32_t left = ask.tries;
  for (int32_t steps = 0; left > 0; ++steps) {
    for (const float to : {1.0f, -1.0f}) {
      if (left == 0 || (steps == 0 && to < 0)) break;
      --left;
      BotBeside way = pair_at(wall.along(ask.at) + to * static_cast<float>(steps) * ask.step);
      // The approach is the shorter sweep of the two and fails the more often.
      if (!passes(ask.at, way.near, ask.mins, ask.maxs)) continue;
      if (!passes(way.near, way.far, ask.mins, ask.maxs)) continue;
      way.tried = ask.tries - left;
      return way;
    }
  }
  return std::nullopt;
}

BotPlace bot_place_under(const Aas& aas, sh::Vec3f point, const BotPlaceAsk& ask) {
  std::optional<BotPlace> place;
  if (ask.starts.empty()) place = let_down(aas, point, ask);
  for (size_t n = 0; n < ask.starts.size() && !place; ++n)
    place = let_down(aas, point + sh::Vec3f{0, 0, ask.starts[n]}, ask);
  return place.value_or(BotPlace{});
}

std::vector<BotPlace> bot_places_in(const Aas& aas, sh::Vec3f mins, sh::Vec3f maxs,
                                    const BotBoxAsk& ask) {
  std::vector<BotPlace> places;
  for (const float wider : {0.0f, ask.wider}) {
    const sh::Vec3f out{wider, wider, 0};
    const sh::Vec3f lo = mins - out, size = maxs + out - lo, mid = lo + size * 0.5f;
    struct Point {
      sh::Vec3f at;
      float off = 0;
    };
    std::vector<Point> points;
    const auto part = [](int32_t n, int32_t of) {
      return (static_cast<float>(n) + 0.5f) / static_cast<float>(of);
    };
    for (int32_t z = 0; z < ask.high; ++z)
      for (int32_t y = 0; y < ask.across; ++y)
        for (int32_t x = 0; x < ask.across; ++x) {
          const sh::Vec3f p =
              lo + sh::Vec3f{size.x * part(x, ask.across), size.y * part(y, ask.across),
                             size.z * part(z, ask.high)};
          points.push_back({p, length(p - mid)});
        }
    std::stable_sort(points.begin(), points.end(),
                     [](const Point& a, const Point& b) { return a.off < b.off; });
    for (const Point& p : points) {
      const BotPlace place = bot_place_under(aas, p.at, ask.place);
      if (place.area == 0 || place.at.z < mins.z - ask.below) continue;
      const bool known = std::any_of(places.begin(), places.end(),
                                     [&](const BotPlace& q) { return q.area == place.area; });
      if (!known) places.push_back(place);
    }
    if (!places.empty() || ask.wider <= 0) break;
  }
  return places;
}

}  // namespace ge::gen3
