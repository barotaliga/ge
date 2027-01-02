// A body stopped by a wall goes along it (step.hpp, `slide_along`). Three corners of its square are
// sent ahead to find the nearest wall; the body goes up to it and the rest of its speed is turned
// along it. Wall running comes of this: the turned speed is longer than the part that faced the
// wall. When that does not get the body on, it goes straight north or south, or else east or west.
//
// ge:summary The slide along a wall: the nearest wall ahead of three corners, the rest along it
// ge:keywords slide wall-slide wall-run corner nearest-wall turn-along slide_along
// ge:skill gen1
// ge:test tests/gen1_move_test.cpp
#include <algorithm>

#include "gen1/fit.hpp"
#include "gen1/path.hpp"
#include "gen1/step.hpp"

namespace ge::gen1 {

namespace {

constexpr int kSearches = 2;
constexpr Fixed kShortOfWall{core::kFixedOne.raw / 32};  // of the move, kept from the wall

struct Wall {
  int line = kNone;
  Fixed at;
};

// A railing is passed over here although it stops the body: the move then fails a second time and
// goes along an axis.
bool stops_slide(const Level& level, const Body& body, const Line& line) {
  if ((line.flags & sectors::kTwoSided) == 0) {
    return !left_of(ray_of(level.map.form, line), body.x, body.y);
  }
  const Opening gap = opening_of(level, line);
  return gap.size() < body.height || gap.top - body.z < body.height ||
         gap.bottom - body.z > kStepUp;
}

Wall nearest_wall(Level& level, const Body& body) {
  const Fixed r = body.radius;
  const Fixed ahead_x = body.vx.raw > 0 ? r : -r, ahead_y = body.vy.raw > 0 ? r : -r;
  const Corner corners[] = {{ahead_x, ahead_y}, {-ahead_x, ahead_y}, {ahead_x, -ahead_y}};
  Wall nearest;
  for (const Corner& c : corners) {
    const Corner from{body.x + c.x, body.y + c.y};
    const Corner to{from.x + body.vx, from.y + body.vy};
    along_path(level, from, to, kPathLines, [&](const Ray&, const Crossing& met) {
      if (!stops_slide(level, body, level.line(met.line))) return true;
      if (nearest.line == kNone || met.at < nearest.at) nearest = {met.line, met.at};
      return false;
    });
  }
  return nearest;
}

// Turns a move along a wall, shorter by the angle between them.
Corner turned_along(const Level& level, const Body& body, const Line& wall, const Corner& move) {
  if (wall.slant == sectors::Slant::along_x) return {move.x, {}};
  if (wall.slant == sectors::Slant::along_y) return {{}, move.y};
  Turn along = angle_to(wall.dx, wall.dy);
  if (left_of(ray_of(level.map.form, wall), body.x, body.y)) along += core::kHalfTurn;
  Turn between = angle_to(move.x, move.y) - along;
  if (between.raw > core::kHalfTurn.raw) between += core::kHalfTurn;
  const Fixed length = product(rough_distance(move.x, move.y), cosine(between));
  return {product(length, cosine(along)), product(length, sine(along))};
}

}  // namespace

void slide_along(Level& level, Body& body) {
  for (int i = 0; i < kSearches; ++i) {
    const Wall wall = nearest_wall(level, body);
    if (wall.line == kNone) break;
    const Fixed to_wall = wall.at - kShortOfWall;
    if (to_wall.raw > 0 && !move_to(level, body, body.x + product(body.vx, to_wall),
                                    body.y + product(body.vy, to_wall))) {
      break;
    }
    const Fixed rest = core::kFixedOne - wall.at;
    if (rest.raw <= 0) return;
    const Corner along = turned_along(level, body, level.line(wall.line),
                                      {product(body.vx, rest), product(body.vy, rest)});
    body.vx = along.x;
    body.vy = along.y;
    if (move_to(level, body, body.x + along.x, body.y + along.y)) return;
  }
  if (!move_to(level, body, body.x, body.y + body.vy)) {
    move_to(level, body, body.x + body.vx, body.y);
  }
}

}  // namespace ge::gen1
