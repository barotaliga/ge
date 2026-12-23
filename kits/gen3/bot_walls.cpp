// Movable walls on a bot map (bot_walls.hpp).
//
// ge:summary Movable walls: the ground they fill found, shut and opened, gaps, bad ground
// ge:keywords bot-map bot-walls shut-area open-area door-gap false-ground wall-on-way
// ge:skill gen3 bots
// ge:test tests/gen3_bot_walls_test.cpp
#include "gen3/bot_walls.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

#include "gen3/aas_sample.hpp"

namespace ge::gen3 {

namespace {

constexpr size_t kMostAreas = 256;   // of one wall
constexpr float kInset = 1;          // a wall's ground is looked for this far inside its reach
constexpr float kOver = 8;           // an unmarked area may reach this far out of the wall
constexpr float kTouch = 1;          // a wall this little into its place is out of it
constexpr float kStep = 18;          // what is left standing of a sunk wall is stepped over so high
constexpr float kLift = 24;          // ground is looked for from this high over a point
constexpr size_t kMostDown = 16;     // areas crossed looking down
constexpr int32_t kMostSteps = 512;  // areas walked along a route

using Box = std::array<std::array<float, 3>, 2>;

std::array<float, 3> axes(sh::Vec3f v) { return {v.x, v.y, v.z}; }
sh::Vec3f vec(const std::array<float, 3>& a) { return {a[0], a[1], a[2]}; }
Box box_of(sh::Vec3f mins, sh::Vec3f maxs) { return {axes(mins), axes(maxs)}; }

bool walks(const Aas& aas, int32_t area) {
  return area > 0 && static_cast<size_t>(area) < aas.settings.size() &&
         aas.settings[static_cast<size_t>(area)].way_count > 0;
}

// The places a body's origin is when its box touches `mins`..`maxs`.
Box reach_of(const Aas& aas, sh::Vec3f mins, sh::Vec3f maxs) {
  sh::Vec3f lo, hi;
  aas_presence_box(aas, kAasPresenceStand, lo, hi);
  return box_of(mins - hi, maxs - lo);
}

bool inside(const AasArea& a, const Box& reach, float over) {
  const Box b = box_of(a.mins, a.maxs);
  for (size_t k = 0; k < 3; ++k)
    if (b[0][k] < reach[0][k] - over || b[1][k] > reach[1][k] + over) return false;
  return true;
}

void hold(BotWalls& w, AasRoutes& routes, BotWall& wall, bool shut) {
  for (const int32_t a : wall.areas) bot_hold_area(w, routes, a, shut ? 1 : -1);
  wall.shut = shut;
  (shut ? w.shuts : w.opens) += 1;
  if (!shut) ++wall.opened;
}

// Whether a wall is out of the place it rests in: moved so far along one axis that what is left of
// it there is a touch or less. Middles and sizes are both taken twice over.
bool out_of_place(const BotWall& wall, const BotWallNow& now) {
  const sh::Vec3f moved = now.mins + now.maxs - wall.mins - wall.maxs;
  const sh::Vec3f sizes = wall.maxs - wall.mins + now.maxs - now.mins;
  const auto past = [](float way, float size) { return std::abs(way) >= size - 2 * kTouch; };
  return past(moved.z, sizes.z) || past(moved.x, sizes.x) || past(moved.y, sizes.y);
}

}  // namespace

BotWalls bot_walls(const Aas& aas) {
  BotWalls w;
  w.held.assign(aas.areas.size(), 0);
  w.through = aas_routes(aas);
  return w;
}

void bot_hold_area(BotWalls& walls, AasRoutes& routes, int32_t area, int32_t more) {
  int32_t& holders = walls.held[static_cast<size_t>(area)];
  holders += more;
  aas_open_area(routes, area, holders == 0);
}

void bot_held_again(const BotWalls& walls, AasRoutes& routes) {
  for (size_t a = 0; a < walls.held.size(); ++a)
    if (walls.held[a] > 0) aas_open_area(routes, static_cast<int32_t>(a), false);
}

int32_t bot_walls_add(BotWalls& walls, const Aas& aas, int32_t entity, int32_t model,
                      sh::Vec3f mins, sh::Vec3f maxs) {
  BotWall wall;
  wall.entity = entity;
  wall.mins = mins;
  wall.maxs = maxs;
  const Box reach = reach_of(aas, mins, maxs);
  const sh::Vec3f in{kInset, kInset, kInset};
  const std::vector<int32_t> met =
      aas_box_areas(aas, vec(reach[0]) + in, vec(reach[1]) - in, kMostAreas);
  // The mark is the model's low byte; where two walls' marks overlap, both numbers' bits.
  const auto mover = static_cast<uint32_t>(aas_marks(aas.version).mover);
  const uint32_t number = static_cast<uint32_t>(model) & 0xFFu;
  const auto marked = [&](int32_t a) {
    const auto contents = static_cast<uint32_t>(aas.settings[static_cast<size_t>(a)].contents);
    return model > 0 && (contents & mover) != 0 &&
           ((contents >> kAasModelShift) & number) == number;
  };
  const bool known = std::any_of(met.begin(), met.end(), [&](int32_t a) { return marked(a); });
  // What lies wholly in the wall's place is shut whatever its mark says: another wall that this
  // match leaves out may stand there too, and its mark is the one the ground was given.
  const float over = known ? kInset : kOver;
  for (const int32_t a : met)
    if (walks(aas, a) && (marked(a) || inside(aas.areas[static_cast<size_t>(a)], reach, over)))
      wall.areas.push_back(a);
  if (wall.areas.empty()) return -1;
  walls.all.push_back(std::move(wall));
  return static_cast<int32_t>(walls.all.size()) - 1;
}

BotWallGap bot_wall_gap(const Aas& aas, sh::Vec3f rest_mins, sh::Vec3f rest_maxs,
                        const BotWallNow& now) {
  BotWallGap gap;
  const Box rest = box_of(rest_mins, rest_maxs), at = box_of(now.mins, now.maxs);
  sh::Vec3f lo, hi;
  for (const int32_t presence : {kAasPresenceStand, kAasPresenceCrouch}) {
    aas_presence_box(aas, presence, lo, hi);
    const Box body = box_of(lo, hi);
    // Beside it (along x, then y), then under and over it (z): the widest that takes the body.
    float widest = 0;
    for (size_t k = 0; k < 3; ++k) {
      const float need = body[1][k] - body[0][k];
      for (const bool low : {true, false}) {
        const float from = low ? rest[0][k] : at[1][k], to = low ? at[0][k] : rest[1][k];
        const float over = std::min(to, rest[1][k]) - std::max(from, rest[0][k]) - need;
        if (over < 0 || (gap.presence != 0 && over <= widest)) continue;
        if (k == 2 && !low && at[1][2] - rest[0][2] > kStep) continue;
        widest = over;
        gap.presence = presence;
        // Across the wall's own place, on the floor it stands on, or on what it left below.
        std::array<float, 3> a = rest[0], b = rest[1];
        a[k] = std::max(from, rest[0][k]) - body[0][k];
        b[k] = std::min(to, rest[1][k]) - body[1][k];
        if (k != 2) a[2] = rest[0][2] - body[0][2];
        b[2] = a[2];
        gap.mins = vec(a);
        gap.maxs = vec(b);
      }
    }
    if (gap.presence != 0) return gap;
  }
  return gap;
}

bool bot_walls_see(BotWalls& walls, const Aas& aas, AasRoutes& routes, size_t index,
                   const BotWallNow& now) {
  BotWall& wall = walls.all[index];
  const bool in_way = now.stands && !out_of_place(wall, now) &&
                      bot_wall_gap(aas, wall.mins, wall.maxs, now).presence == 0;
  const bool changed = in_way != wall.shut;
  if (changed) hold(walls, routes, wall, in_way);
  if (wall.shut)
    for (const int32_t a : wall.areas) aas_open_area(routes, a, false);
  return changed;
}

void bot_walls_drop(BotWalls& walls, AasRoutes& routes) {
  for (BotWall& wall : walls.all)
    if (wall.shut) hold(walls, routes, wall, false);
}

int32_t bot_wall_on_way(BotWalls& walls, const Aas& aas, int32_t area, sh::Vec3f origin,
                        int32_t goal, int32_t allowed, int32_t& time) {
  time = 0;
  int32_t way = 0, first = 0;
  if (!aas_route(walls.through, area, &origin, goal, allowed, first, way)) return -1;
  time = first;
  const auto shut_wall = [&](int32_t a) {
    for (size_t n = 0; n < walls.all.size(); ++n) {
      const BotWall& w = walls.all[n];
      if (w.shut && std::find(w.areas.begin(), w.areas.end(), a) != w.areas.end())
        return static_cast<int32_t>(n);
    }
    return -1;
  };
  // The way on from `area`: by what is left beyond each way out of it, as a bot under way picks
  // one, since the answer for a whole route names no way in an area two clusters share.
  const auto next = [&]() {
    const AasAreaSettings& s = aas.settings[static_cast<size_t>(area)];
    int32_t best = -1, soonest = 0;
    for (int32_t n = s.first_way; n < s.first_way + s.way_count; ++n) {
      const AasWay& w = aas.ways[static_cast<size_t>(n)];
      int32_t left = 0, unused = 0;
      if ((tfl_of(travel_of(w)) & ~allowed) != 0) continue;
      if (!aas_route(walls.through, w.area, &w.end, goal, allowed, left, unused)) continue;
      left += w.time + aas_area_time(aas, area, origin, w.start);
      if (best >= 0 && left >= soonest) continue;
      best = n;
      soonest = left;
    }
    return best;
  };
  // The ground underfoot is not in the way: a bot in the doorway is past the wall.
  for (int32_t step = 0; step < kMostSteps && area != goal; ++step) {
    way = next();
    if (way < 0) return -1;
    const AasWay& w = aas.ways[static_cast<size_t>(way)];
    if (walls.held[static_cast<size_t>(w.area)] > 0) return shut_wall(w.area);
    area = w.area;
    origin = w.end;
  }
  return -1;
}

int32_t bot_ground_under(const Aas& aas, sh::Vec3f point, float drop, sh::Vec3f* at, bool lowest) {
  sh::Vec3f from = point;
  from.z += kLift;
  sh::Vec3f to = from;
  to.z -= drop;
  int32_t found = 0;
  for (const AasCrossing& c : aas_trace_areas(aas, from, to, kMostDown)) {
    if (!walks(aas, c.area)) continue;
    found = c.area;
    if (at != nullptr) *at = c.at;
    if (!lowest) break;
  }
  return found;
}

std::vector<BotAreaSpread> bot_area_spread(const Aas& aas) {
  constexpr float kFar = std::numeric_limits<float>::max();
  std::vector<BotAreaSpread> spread(aas.areas.size(), {{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}});
  const auto take = [&](int32_t area, sh::Vec3f p) {
    BotAreaSpread& b = spread[static_cast<size_t>(area)];
    b.mins = {std::min(b.mins.x, p.x), std::min(b.mins.y, p.y), std::min(b.mins.z, p.z)};
    b.maxs = {std::max(b.maxs.x, p.x), std::max(b.maxs.y, p.y), std::max(b.maxs.z, p.z)};
  };
  for (size_t a = 1; a < aas.areas.size(); ++a) {
    const AasAreaSettings& s = aas.settings[a];
    for (int32_t n = 0; n < s.way_count; ++n) {
      const AasWay& way = aas.ways[static_cast<size_t>(s.first_way) + static_cast<size_t>(n)];
      take(static_cast<int32_t>(a), way.start);
      take(way.area, way.end);
    }
  }
  return spread;
}

std::vector<int32_t> bot_false_ground(const Aas& aas, const BotFalseRule& rule) {
  const std::vector<BotAreaSpread> spread = bot_area_spread(aas);
  std::vector<int32_t> bad;
  for (size_t a = 1; a < aas.areas.size(); ++a) {
    if (spread[a].mins.x > spread[a].maxs.x) continue;
    const sh::Vec3f size = aas.areas[a].maxs - aas.areas[a].mins;
    const sh::Vec3f ways = spread[a].maxs - spread[a].mins;
    const bool wide =
        length(size) >= kBotEndless
            ? length(ways) > rule.endless
            : rule.slack >= 0 && (ways.x > size.x + rule.slack || ways.y > size.y + rule.slack ||
                                  ways.z > size.z + rule.slack);
    if (wide) bad.push_back(static_cast<int32_t>(a));
  }
  return bad;
}

int32_t bot_shut_false_ground(BotWalls& walls, const Aas& aas, AasRoutes& routes,
                              const BotFalseRule& rule) {
  walls.false_ground = bot_false_ground(aas, rule);
  for (const int32_t a : walls.false_ground) {
    bot_hold_area(walls, routes, a, 1);
    aas_open_area(walls.through, a, false);
  }
  return static_cast<int32_t>(walls.false_ground.size());
}

}  // namespace ge::gen3
