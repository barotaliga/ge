// WHAT IS AROUND A BLAST (docs/rendering.md § No two explosions alike): the walls, the floor, the
// roof and the body near where something went off, and the shape its fire takes among them. The
// fire cannot go on into a wall, so it is flat on that side and swells out of the others: a dome on
// a floor, a plume out of a corner, a pancake under a low roof.
//
// - THE ROOM (`BlastRoom`) is a frame of three square directions with how far the nearest surface
//   is each way along them, and the nearest body. `feel_room` fills it ONCE, as the blast goes off,
//   with a dozen rays through the game's own trace: the first direction is out of the surface it
//   went off against (up in the open air), the second out of the nearest other surface that stands
//   across it, so a corner's walls are found whichever way they face. The rays go the same way
//   every time, so every viewer of the same blast feels the same room.
// - THE FIT (`fit_ball`), every frame: a ball of the fire's radius about its centre, pressed flat
//   where a surface is nearer than most of that radius, what it loses there given to the sides
//   with room (`kFitMost` of the radius at most), the centre held off every surface. The ball grows
//   and rises, so a smoke that meets the roof seconds later spreads out along it then.
//
// Pure: no GPU, no clock.
//
// ge:summary What is around a blast (walls, roof, bodies) and the shape its fire takes among them
// ge:keywords render explosion blast room corner wall floor roof ceiling body player confine
// ge:keywords feel_room fit_ball blast_room blast_body squash pancake plume
// ge:skill render
// ge:test tests/render_blast_room_test.cpp
#pragma once

#include <cmath>
#include <span>

namespace ge::render {

inline constexpr double kOpenM = 1e6;      // no surface that way, m
inline constexpr double kRoomReach = 4.5;  // how far `feel_room` looks, blast radii
inline constexpr double kFitMost = 1.55;   // the most a side swells for what the others lost

struct BlastRoom {
  bool felt = false;           // false: only the surface the blast went off against is known
  double from[3] = {0, 0, 0};  // where the distances are measured from, world m
  double axis[3][3] = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}};  // unit, square to one another
  // m to the surface along +axis 0, -axis 0, +axis 1, ...
  double wall[6] = {kOpenM, kOpenM, kOpenM, kOpenM, kOpenM, kOpenM};
  double body[3] = {0, 0, 0};  // the nearest body's nearest point of its spine, world m
  double body_r = 0;           // its radius, m (0: none near)
};

// Something standing by a blast: an upright capsule (a player, a monster).
struct BlastBody {
  double at[3] = {0, 0, 0};  // its middle, world m
  double radius = 0.4;
  double half_height = 0.5;  // its spine's, m
};

struct RoomHit {
  double dist = 0;               // m along the ray
  double normal[3] = {0, 0, 0};  // the surface's, out of it, unit
};

// The square frame whose first direction is `up` and whose second is as near `side` as it can be
// (`side` along `up`: any).
void room_frame(const double up[3], const double side[3], double axis[3][3]);
// The nearest of `bodies` to `at` within `reach_m`, put into the room.
void feel_bodies(BlastRoom& room, const double at[3], double reach_m,
                 std::span<const BlastBody> bodies);

// The room round `at`: `normal` the surface's the blast went off against (null in the open air),
// `radius_m` the blast's radius (look_of(b).radius_m * b.scale). `trace(from, dir, reach, hit)` is
// the game's: true and `hit` filled when a solid surface of the level (not a body) is nearer than
// `reach` m along the unit `dir`. 13 calls.
template <class Trace>
BlastRoom feel_room(const double at[3], const double* normal, double radius_m, Trace&& trace,
                    std::span<const BlastBody> bodies = {}) {
  BlastRoom room;
  room.felt = true;
  const double up[3] = {0, 1, 0}, any[3] = {1, 0, 0};
  const double* first = normal ? normal : up;
  const double reach = kRoomReach * radius_m, off = normal ? 0.1 * radius_m : 0;
  for (int k = 0; k < 3; ++k) room.from[k] = at[k] + off * first[k];
  room_frame(first, any, room.axis);
  // The nearest surface that stands across the first direction, by eight rays round it.
  RoomHit hit, near;
  near.dist = reach;
  bool found = false;
  constexpr double kDiag = 0.70710678118654752;
  constexpr double kEighths[8][2] = {{1, 0},  {kDiag, kDiag},   {0, 1},  {-kDiag, kDiag},
                                     {-1, 0}, {-kDiag, -kDiag}, {0, -1}, {kDiag, -kDiag}};
  for (const auto& r : kEighths) {
    double d[3];
    for (int k = 0; k < 3; ++k) d[k] = r[0] * room.axis[1][k] + r[1] * room.axis[2][k];
    if (!trace(room.from, d, reach, hit)) continue;
    double across = 0, square = 0;
    for (int k = 0; k < 3; ++k) {
      across += hit.normal[k] * first[k];
      square -= hit.normal[k] * d[k];
    }
    const double dist = hit.dist * (square > 0 ? square : 1);  // square to it, not along the ray
    if (std::abs(across) > 0.7 || dist >= near.dist) continue;
    near = hit;
    near.dist = dist;
    found = true;
  }
  if (found) room_frame(first, near.normal, room.axis);
  for (int i = 0; i < 6; ++i) {
    double d[3];
    for (int k = 0; k < 3; ++k) d[k] = (i & 1 ? -1 : 1) * room.axis[i / 2][k];
    if (i == 1 && normal) {
      room.wall[i] = off;
    } else if (trace(room.from, d, reach, hit)) {
      room.wall[i] = hit.dist;
    }
  }
  // Shut in on every side: a trace begun inside a solid, not a room.
  bool open = false;
  for (const double w : room.wall) open = open || w > 0.2 * radius_m;
  if (!open) return {};
  feel_bodies(room, room.from, 1.6 * radius_m, bodies);
  return room;
}

// A ball among the walls: an ellipsoid along the room's axes.
struct BallFit {
  double centre[3];  // world, m
  double half[3];    // its half sizes along the room's axes, m
};
// The ball of `radius_m` about `centre`, each side `lean` of it long (1: a true ball), fitted.
BallFit fit_ball(const BlastRoom& room, const double centre[3], double radius_m,
                 const double lean[6]);

}  // namespace ge::render
