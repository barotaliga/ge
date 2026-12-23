// kits/brush/app/pool_cut.hpp: a pool is drawn where the map has its liquid. A corridor that runs
// slantwise through a pool between its own walls is lower than the water and dry, and a box laid
// over the pool put water over its floor.
//
// ge:summary Tests: a pool cut into rectangles keeps off a dry corridor and covers all its water
// ge:keywords test brush pool cut dry corridor floor diagonal cut_to_liquid liquid water lava
// ge:skill brush testing
#include "brush/app/pool_cut.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "brush/compile/compile.hpp"
#include "brush/read.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace mc = ge::brush::mapc;

constexpr double kRoom = 384;  // map units: the room's side
constexpr double kLevel = 32;  // the liquid's level over the floor
constexpr double kHalf = 32;   // half the corridor's width
constexpr double kWall = 16;   // its walls' thickness
const double kSlant = std::sqrt(0.5);

// How far a point of the plan is to the side of the corridor's middle line (x = y), signed.
double aside(double x, double y) { return (x - y) * kSlant; }

// `b` cut by a slanted plane: what is left is on the side `sign` of `at` from the middle line.
void cut_slant(mc::Brush* b, double at, double sign) {
  mc::Side s = b->sides[0];
  s.plane.n = {-sign * kSlant, sign * kSlant, 0};
  s.plane.d = -sign * at;
  b->sides.push_back(s);
}

// A room with a pool of `liquid` over its whole floor, but for a dry corridor from one corner to
// the other between two walls that stand out of the liquid (`corridor`).
br::Map pool_room(const std::string& liquid, bool corridor, double thick = kWall) {
  mc::Source src;
  mc::Entity world;
  world.keys = {{"classname", "worldspawn"}, {"light", "10"}};
  const double r = kRoom, t = 16, h = 128;
  const std::array<std::array<mc::V3, 2>, 6> slabs = {{{{{-t, -t, -t}, {r + t, r + t, 0}}},
                                                       {{{-t, -t, h}, {r + t, r + t, h + t}}},
                                                       {{{-t, -t, 0}, {0, r + t, h}}},
                                                       {{{r, -t, 0}, {r + t, r + t, h}}},
                                                       {{{0, -t, 0}, {r, 0, h}}},
                                                       {{{0, r, 0}, {r, r + t, h}}}}};
  for (const auto& s : slabs) world.brushes.push_back(mc::box_brush(s[0], s[1], "stone"));
  if (corridor) {
    for (const double side : {-1.0, 1.0}) {
      mc::Brush wall = mc::box_brush({0, 0, 0}, {r, r, kLevel + 16}, "stone");
      cut_slant(&wall, side * kHalf, side);
      cut_slant(&wall, side * (kHalf + thick), -side);
      world.brushes.push_back(wall);
      mc::Brush wet = mc::box_brush({0, 0, 0}, {r, r, kLevel}, liquid);
      cut_slant(&wet, side * (kHalf + thick), side);
      world.brushes.push_back(wet);
    }
  } else {
    world.brushes.push_back(mc::box_brush({0, 0, 0}, {r, r, kLevel}, liquid));
  }
  src.entities.push_back(world);
  mc::Entity start;
  start.keys = {{"classname", "info_player_start"}, {"origin", "64 64 56"}};
  src.entities.push_back(start);
  std::vector<uint8_t> bytes;
  mc::CompileReport rep;
  std::string err;
  CHECK_MSG(mc::compile_map(src, {}, &bytes, &rep, &err), "compile failed: " + err);
  br::Map m;
  CHECK_MSG(br::read_bsp(bytes, &m, &err), "read failed: " + err);
  return m;
}

// The room's pool as it is before any cut: one box from wall to wall.
ba::LiquidPatch whole_pool() {
  ba::LiquidPatch p;
  p.level = kLevel * br::kUnitM;
  p.box[0] = p.box[1] = 0;
  p.box[2] = p.box[3] = kRoom * br::kUnitM;
  p.area = p.largest = p.box[2] * p.box[3];
  return p;
}

// How many of the pieces lie over a point of the plan (map units).
int over(const std::vector<ba::LiquidPatch>& pieces, double x, double y) {
  int n = 0;
  const double a = x * br::kUnitM, b = y * br::kUnitM;
  for (const ba::LiquidPatch& p : pieces)
    n += p.box[0] < a && a < p.box[2] && p.box[1] < b && b < p.box[3] ? 1 : 0;
  return n;
}

void check_corridor(const std::string& liquid) {
  ba::LiquidPatch pool = whole_pool();
  pool.kind = liquid == "*lava1" ? ba::kLava : liquid == "*slime1" ? ba::kSlime : ba::kWater;
  const std::vector<ba::LiquidPatch> pieces = ba::cut_to_liquid(pool_room(liquid, true), pool);
  CHECK_MSG(pieces.size() > 1 && pieces.size() <= size_t(ba::kCutPieces),
            liquid + ": " + std::to_string(pieces.size()) + " pieces");
  int wet = 0, bare = 0, twice = 0, flooded = 0;
  for (int j = 3; j < int(kRoom); j += 5) {
    for (int i = 3; i < int(kRoom); i += 5) {
      const double x = i, y = j;
      const double off = std::fabs(aside(x, y));
      const int n = over(pieces, x, y);
      if (off < kHalf - 4) flooded += n > 0;  // a cell's width clear of the wall
      if (off <= kHalf + kWall) continue;
      ++wet, bare += n == 0, twice += n > 1;
    }
  }
  CHECK_MSG(flooded == 0, liquid + ": over the dry floor at " + std::to_string(flooded));
  CHECK_MSG(bare * 50 <= wet,
            liquid + ": bare at " + std::to_string(bare) + " of " + std::to_string(wet));
  CHECK_MSG(twice == 0, liquid + ": laid twice at " + std::to_string(twice));
}

}  // namespace

TEST(a_dry_corridor_through_a_pool_has_no_liquid_over_its_floor) {
  // Niclas, 2026-12-23 (e2m1): water stood on a dry corridor's floor and through its walls.
  for (const char* liquid : {"*water1", "*slime1", "*lava1"}) check_corridor(liquid);
}

TEST(a_lava_is_not_cut_into_slivers) {
  // xreactor: dark steps ran across the lava between the slivers along its slanted rim.
  const br::Map room = pool_room("*lava1", true, 8);  // thin walls: short stairs
  ba::LiquidPatch pool = whole_pool();
  const auto thinnest = [](const std::vector<ba::LiquidPatch>& pieces) {
    double least = 1e9;
    for (const ba::LiquidPatch& p : pieces)
      least = std::min({least, p.box[2] - p.box[0], p.box[3] - p.box[1]});
    return least;
  };
  CHECK_MSG(thinnest(ba::cut_to_liquid(room, pool)) < ba::kCutLavaLeastM, "no sliver to refuse");
  pool.kind = ba::kLava;
  CHECK(thinnest(ba::cut_to_liquid(room, pool)) >= ba::kCutLavaLeastM);
}

TEST(a_pool_that_fills_its_box_stays_whole) {
  const ba::LiquidPatch pool = whole_pool();
  const std::vector<ba::LiquidPatch> pieces = ba::cut_to_liquid(pool_room("*water1", false), pool);
  CHECK(pieces.size() == 1);
  CHECK_BITS(pieces[0].box[2], pool.box[2]);
}

TEST(a_pool_too_ragged_for_the_pieces_left_stays_whole) {
  // A bare half of a pool is worse than a wet corridor.
  CHECK(ba::cut_to_liquid(pool_room("*water1", true), whole_pool(), 2).size() == 1);
}
