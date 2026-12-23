// Ground asked of the world (bot_ground.hpp).
//
// ge:summary Marked ground tested with a body, the way beside a wall, places under and round things
// ge:keywords bot-map marked-ground wall-look way-beside-wall place-under places-in-box
// ge:skill gen3 bots
// ge:test tests/gen3_bot_ground_test.cpp
#include "gen3/bot_ground.hpp"

#include <algorithm>
#include <cstddef>

#include "gen3/aas_sample.hpp"

namespace ge::gen3 {

namespace {

bool stands_there(const Aas& aas, int32_t area) {
  if (area <= 0 || static_cast<size_t>(area) >= aas.settings.size()) return false;
  const AasAreaSettings& s = aas.settings[static_cast<size_t>(area)];
  return s.way_count > 0;
}

}  // namespace

BotMarkedGround bot_marked_ground(const Aas& aas, float lift) {
  const int32_t mover = aas_marks(aas.version).mover;
  const std::vector<BotAreaSpread> spread = bot_area_spread(aas);
  BotMarkedGround ground;
  for (size_t a = 1; a < aas.areas.size(); ++a) {
    if ((aas.settings[a].contents & mover) == 0 || aas.settings[a].way_count <= 0) continue;
    BotMarkedArea m;
    m.area = static_cast<int32_t>(a);
    const bool endless = length(aas.areas[a].maxs - aas.areas[a].mins) >= kBotEndless;
    if (!endless) {
      m.middle = aas.areas[a].center;
    } else {
      m.middle = (spread[a].mins + spread[a].maxs) * 0.5f;
      m.middle.z += lift;
    }
    ground.all.push_back(m);
  }
  return ground;
}

int32_t bot_ground_look(BotMarkedGround& ground, const BotWalls& walls, AasRoutes& routes,
                        sh::Vec3f half, const BotStands& stands) {
  int32_t changed = 0;
  for (BotMarkedArea& m : ground.all) {
    const bool shut = stands(m.middle - half, m.middle + half);
    if (shut == m.shut) continue;
    m.shut = shut;
    ++changed;
    ++(shut ? ground.shuts : ground.opens);
    if (shut || walls.held[static_cast<size_t>(m.area)] == 0) aas_open_area(routes, m.area, !shut);
  }
  return changed;
}

void bot_ground_say(const BotMarkedGround& ground, AasRoutes& routes) {
  for (const BotMarkedArea& m : ground.all)
    if (m.shut) aas_open_area(routes, m.area, false);
}

std::optional<BotBeside> bot_way_beside(const BotBesideAsk& ask, const BotPasses& passes) {
  const sh::Vec3f size = ask.wall_maxs - ask.wall_mins,
                  mid = (ask.wall_mins + ask.wall_maxs) * 0.5f;
  const bool thin_x = size.x < size.y;
  const float reach = ask.off + (thin_x ? size.x : size.y) * 0.5f;
  const bool low_side = thin_x ? ask.at.x < mid.x : ask.at.y < mid.y;
  BotBeside way;
  for (int32_t n = 0; n < ask.tries; ++n) {
    const float slide = static_cast<float>((n + 1) / 2) * (n % 2 != 0 ? ask.step : -ask.step);
    way.near = way.far = ask.at;
    (thin_x ? way.near.y : way.near.x) += slide;
    (thin_x ? way.far.y : way.far.x) += slide;
    (thin_x ? way.near.x : way.near.y) = (thin_x ? mid.x : mid.y) + (low_side ? -reach : reach);
    (thin_x ? way.far.x : way.far.y) = (thin_x ? mid.x : mid.y) + (low_side ? reach : -reach);
    way.tried = n + 1;
    if (passes(way.near, way.far, ask.mins, ask.maxs) &&
        passes(ask.at, way.near, ask.mins, ask.maxs))
      return way;
  }
  return std::nullopt;
}

BotPlace bot_place_under(const Aas& aas, sh::Vec3f point, const BotPlaceAsk& ask) {
  constexpr float kHere[] = {0};
  for (const float up : ask.starts.empty() ? std::span<const float>(kHere) : ask.starts) {
    sh::Vec3f from = point;
    from.z += up;
    if (aas_area_at(aas, from) == 0) continue;
    sh::Vec3f to = from;
    to.z -= ask.drop;
    const AasHit hit = aas_trace(aas, from, to, ask.presence, nullptr, -1);
    if (hit.start_solid || hit.fraction >= 1) continue;
    const int32_t area = hit.last_area != 0 ? hit.last_area : aas_area_at(aas, hit.end);
    if (stands_there(aas, area)) return {area, hit.end};
  }
  return {};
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
