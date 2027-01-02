// The window an aim keeps between the edges on its way, and the flight of a shot (aim.hpp).
//
// ge:summary The aim's window narrowed by each gap, and what stops a shot at a line or a body
// ge:keywords aim window slope shot stop sky mark range muzzle
// ge:skill gen1
// ge:test tests/gen1_path_test.cpp
#include "gen1/aim.hpp"

#include <algorithm>

#include "gen1/path.hpp"

namespace ge::gen1 {

namespace {

constexpr Fixed kSteepest{core::kFixedOne.raw * 5 / 8};
constexpr Fixed kMarkOffWall = from_units(4);
constexpr Fixed kMarkOffBody = from_units(10);

// Shots leave a little over the middle of a body.
Fixed muzzle(const Body& body) { return body.z + Fixed{body.height.raw >> 1} + from_units(8); }

// The path's end: only the whole units of a range count here.
Corner end_of(const Body& body, Turn facing, Fixed range) {
  const auto reach = static_cast<uint32_t>(core::floor_of(range));
  const auto times = [reach](Fixed a) {
    return Fixed{static_cast<int32_t>(reach * static_cast<uint32_t>(a.raw))};
  };
  return {body.x + times(cosine(facing)), body.y + times(sine(facing))};
}

struct Slopes {
  Fixed top, bottom;
};
Slopes slopes_to(const Body& body, Fixed from, Fixed distance) {
  return {quotient(body.head() - from, distance), quotient(body.z - from, distance)};
}

// What a gap leaves of a window. False when nothing is.
bool narrow(const Level& level, const Line& line, Fixed from, Fixed distance, Slopes* window) {
  if ((line.flags & sectors::kTwoSided) == 0) return false;
  const Opening gap = opening_of(level, line);
  if (gap.bottom >= gap.top) return false;
  const Room& front = level.room(line.front_room);
  const Room& back = level.room(line.back_room);
  if (front.floor.height != back.floor.height) {
    window->bottom = std::max(window->bottom, quotient(gap.bottom - from, distance));
  }
  if (front.ceiling.height != back.ceiling.height) {
    window->top = std::min(window->top, quotient(gap.top - from, distance));
  }
  return window->top > window->bottom;
}

// Rooms of one floor and one ceiling let a shot through, whatever is between those.
bool stops_shot(const Level& level, const Line& line, Fixed from, Fixed distance, Fixed slope) {
  if ((line.flags & sectors::kTwoSided) == 0) return true;
  const Opening gap = opening_of(level, line);
  const Room& front = level.room(line.front_room);
  const Room& back = level.room(line.back_room);
  if (front.floor.height != back.floor.height && quotient(gap.bottom - from, distance) > slope)
    return true;
  return front.ceiling.height != back.ceiling.height && quotient(gap.top - from, distance) < slope;
}

// Nothing is left by a shot into the sky, nor by one into any part of a wall between two rooms
// under it.
bool lost_in_sky(const Level& level, const Line& line, Fixed z) {
  const Room& front = level.room(line.front_room);
  if (!is_sky(level.map.form, front.ceiling)) return false;
  if (z > front.ceiling.height) return true;
  return line.back_room != kNone && is_sky(level.map.form, level.room(line.back_room).ceiling);
}

}  // namespace

Aim aim_along(Level& level, const Body& shooter, Turn facing, Fixed range) {
  const Fixed from = muzzle(shooter);
  Slopes window{kSteepest, -kSteepest};
  Aim aim{kNone, {}, facing};
  const auto visit = [&](const Ray&, const Crossing& met) {
    const Fixed distance = product(range, met.at);
    if (met.line != kNone) return narrow(level, level.line(met.line), from, distance, &window);
    const Body& body = level.bodies[size_t(met.body)];
    if (body.self == shooter.self || !body.is(kShootable)) return true;
    const Slopes part = slopes_to(body, from, distance);
    if (part.top < window.bottom || part.bottom > window.top) return true;
    const Fixed top = std::min(part.top, window.top);
    const Fixed bottom = std::max(part.bottom, window.bottom);
    aim.target = body.self;
    aim.slope = {(top + bottom).raw / 2};
    return false;
  };
  along_path(level, {shooter.x, shooter.y}, end_of(shooter, facing, range),
             kPathLines | kPathBodies, visit);
  return aim;
}

Aim aim_ahead(Level& level, const Body& shooter) {
  for (const Turn aside : {Turn{}, kAimAside, -kAimAside}) {
    const Aim aim = aim_along(level, shooter, shooter.facing + aside, kAimRange);
    if (aim.target != kNone) return aim;
  }
  return {kNone, {}, shooter.facing};
}

ShotHit shoot_along(Level& level, Body& shooter, Turn facing, Fixed range, Fixed slope) {
  const Fixed from = muzzle(shooter);
  ShotHit hit;
  const auto mark = [&](const Ray& path, Fixed at, Fixed short_of) {
    const Fixed part = at - quotient(short_of, range);
    hit.x = path.x + product(path.dx, part);
    hit.y = path.y + product(path.dy, part);
    hit.z = from + product(slope, product(part, range));
  };
  const auto visit = [&](const Ray& path, const Crossing& met) {
    const Fixed distance = product(range, met.at);
    if (met.line != kNone) {
      const Line& line = level.line(met.line);
      if (line.kind != 0 && level.hooks.shot != nullptr) {
        level.hooks.shot(level.hooks.game, level, met.line, shooter);
      }
      if (!stops_shot(level, line, from, distance, slope)) return true;
      mark(path, met.at, kMarkOffWall);
      if (!lost_in_sky(level, line, hit.z)) hit.line = met.line;
      return false;
    }
    const Body& body = level.bodies[size_t(met.body)];
    if (body.self == shooter.self || !body.is(kShootable)) return true;
    const Slopes part = slopes_to(body, from, distance);
    if (part.top < slope || part.bottom > slope) return true;
    mark(path, met.at, kMarkOffBody);
    hit.body = met.body;
    return false;
  };
  along_path(level, {shooter.x, shooter.y}, end_of(shooter, facing, range),
             kPathLines | kPathBodies, visit);
  return hit;
}

}  // namespace ge::gen1
