// The nav's SQUEEZES: a corridor whose room for the player's box is narrower than the grid's
// spacing can lie wholly between two rows of columns, and the nav then has no node in it: the room
// it leads from is sealed on the graph (Scourge of Armagon's hip2m3, whose start arena's ways out
// leave the box about 20 units of room, between the columns 32 apart). From each floor, a
// neighbouring column with no floor near its height, the box in the rock there at that height, is
// sampled again a little to either side; a level floor found there, with no node near it, becomes
// a node in the column that holds it, and is itself looked past in turn, so a long narrow way is
// followed to its end.
//
// ge:summary The nav's squeeze nodes: floors in a corridor narrower than the grid, found off the
// ge:summary columns beside a node and followed along the way
// ge:keywords nav squeeze narrow-corridor between-columns grid-aliasing nav_add_squeezes
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#include <cstdint>
#include <deque>
#include <vector>

#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kRise = 18;           // a squeeze's floor lies within this of the node's, units
constexpr float kFloorNormal = 0.7f;  // a floor's plane is at least this level
// The sideways samples, units off the neighbouring column's line, nearest first: every four, since
// a way eight wider than a player leaves his middle no more (the last map's nook, a slot of five).
constexpr float kSide[] = {0, 4, -4, 8, -8, 12, -12, 16, -16, 20, -20, 24, -24};
constexpr float kSpan = 32;  // the room's middle is looked for this far to either side, units
// LEDGES (`add_ledges`): the samples round a floor, units off it each way and between two.
constexpr float kLedgeStep = 8;  // a ledge is looked for on a grid this fine, units,
constexpr int kLedgeSteps = 3;   // and as many steps of it each way (24 units)
constexpr float kLedgeUp = 44;   // a ledge at most this far over the floor below it (a jump), units

// The columns' floors as the two searches here read and grow them.
struct Columns {
  const NavGraph& g;
  std::vector<std::vector<Vec3f>>& floors;

  bool at(Vec3f p, int32_t& i, int32_t& j) const {
    if (p.x < g.lo.x || p.y < g.lo.y) return false;
    i = static_cast<int32_t>((p.x - g.lo.x) / g.set.spacing);
    j = static_cast<int32_t>((p.y - g.lo.y) / g.set.spacing);
    return i < g.cols && j < g.rows;
  }
  size_t of(int32_t i, int32_t j) const {
    return static_cast<size_t>(i) * static_cast<size_t>(g.rows) + static_cast<size_t>(j);
  }
  // A floor within `rise` of p's height and three quarters of a column across of it (a place off
  // the grid counts as known: nothing is added there).
  bool known(Vec3f p, float rise) const {
    int32_t i = 0, j = 0;
    if (!at(p, i, j)) return true;
    const float sp = g.set.spacing;
    for (int32_t di = -1; di <= 1; di++)
      for (int32_t dj = -1; dj <= 1; dj++) {
        if (i + di < 0 || j + dj < 0 || i + di >= g.cols || j + dj >= g.rows) continue;
        for (const Vec3f& f : floors[of(i + di, j + dj)]) {
          const float dx = f.x - p.x, dy = f.y - p.y, dz = f.z - p.z;
          if (dz <= rise && -dz <= rise && dx * dx + dy * dy < sp * sp * 0.5625f) return true;
        }
      }
    return false;
  }
};

// The floor under the player's box at (x, y) between `top` and `bottom`, if there is one.
bool floor_at(const MoveWorld& world, float x, float y, float top, float bottom, Vec3f& out) {
  if (!box_free(world, {x, y, top})) return false;
  const HullTrace tr = player_trace(world, {x, y, top}, {x, y, bottom});
  if (tr.startsolid || tr.fraction == 1 || tr.plane.normal.z < kFloorNormal) return false;
  out = tr.endpos;
  return true;
}

// LEDGES narrower than the grid, along a wall or round a pillar (a climb of high steps, each a
// strip for the player's origin that falls between two columns; e2m6's way up from its flooded
// tunnel): a floor a jump over one already known, within kLedgeSteps of it, whose strip is
// narrower than a column one way, gets a node in the middle of the strip, is followed along its
// length and climbed from in its turn. A wider floor is the grid's.
int64_t add_ledges(const MoveWorld& world, Columns& c, NavVoid& unsealed) {
  std::deque<Vec3f> todo;
  for (const std::vector<Vec3f>& fl : c.floors)
    for (const Vec3f& f : fl) todo.push_back(f);
  size_t grid = todo.size();  // the grid's own floors come first: no strip to follow from them
  int64_t added = 0;
  while (!todo.empty()) {
    const Vec3f f = todo.front();
    todo.pop_front();
    const float least = grid > 0 ? f.z + kRise : f.z - 2;
    if (grid > 0) grid--;
    for (int ix = -kLedgeSteps; ix <= kLedgeSteps; ix++)
      for (int iy = -kLedgeSteps; iy <= kLedgeSteps; iy++) {
        const float dx = kLedgeStep * static_cast<float>(ix);
        const float dy = kLedgeStep * static_cast<float>(iy);
        Vec3f t{};
        if (!floor_at(world, f.x + dx, f.y + dy, f.z + kLedgeUp, least, t)) continue;
        if (c.known(t, 2)) continue;
        // How far the same floor runs each way along x and along y.
        float run[2][2] = {};
        for (int axis = 0; axis < 2; axis++)
          for (int way = 0; way < 2; way++)
            while (run[axis][way] < kSpan) {
              const float d = (run[axis][way] + 2) * (way == 0 ? -1.0f : 1.0f);
              Vec3f u{};
              if (!floor_at(world, t.x + (axis == 0 ? d : 0), t.y + (axis == 1 ? d : 0), t.z + 1,
                            t.z - 2, u))
                break;
              run[axis][way] += 2;
            }
        const bool thin_x = run[0][0] + run[0][1] < c.g.set.spacing;
        const bool thin_y = run[1][0] + run[1][1] < c.g.set.spacing;
        if (!thin_x && !thin_y) continue;
        if (thin_x) t.x += (run[0][1] - run[0][0]) * 0.5f;
        if (thin_y) t.y += (run[1][1] - run[1][0]) * 0.5f;
        int32_t i = 0, j = 0;
        if (!c.at(t, i, j) || c.known(t, 2) || !floor_at(world, t.x, t.y, t.z + 1, t.z - 2, t) ||
            nav_floor_in_void(world, t, unsealed))
          continue;
        c.floors[c.of(i, j)].push_back(t);
        todo.push_back(t);
        added++;
      }
  }
  return added;
}

}  // namespace

int64_t nav_add_squeezes(const MoveWorld& world, const NavGraph& g,
                         std::vector<std::vector<Vec3f>>& col_floors) {
  const float sp = g.set.spacing;
  Columns c{g, col_floors};
  std::deque<Vec3f> todo;
  for (const std::vector<Vec3f>& fl : col_floors)
    for (const Vec3f& f : fl) todo.push_back(f);
  NavVoid unsealed;
  int64_t added = 0;
  constexpr float kDir[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  while (!todo.empty()) {
    const Vec3f f = todo.front();
    todo.pop_front();
    for (const auto& d : kDir) {
      const Vec3f p{f.x + d[0] * sp, f.y + d[1] * sp, f.z};
      // Only a column in the rock at his height: an open one is a drop's edge or a chasm, whose
      // far lips a node beside the column would only invite a jump onto (hip2m3's lava cleft).
      if (c.known(p, kRise) || box_free(world, {p.x, p.y, f.z + 1})) continue;
      for (const float side : kSide) {
        // Sideways: across the way from f to p.
        const Vec3f q{p.x - d[1] * side, p.y + d[0] * side, f.z + kRise + 1};
        if (!box_free(world, q)) continue;
        const HullTrace tr = player_trace(world, q, {q.x, q.y, f.z - kRise - 1});
        if (tr.startsolid || tr.fraction == 1 || tr.plane.normal.z < kFloorNormal) continue;
        // The middle of a narrow way, across it, on its floor: a node at the way's edge leaves no
        // room for a door's lip that stands in it once open (hip3m1's secret nook).
        const float ax = -d[1], ay = d[0];
        float lo = 0, hi = 0;
        const Vec3f e{tr.endpos.x, tr.endpos.y, tr.endpos.z + 1};
        while (lo > -kSpan && box_free(world, {e.x + ax * (lo - 2), e.y + ay * (lo - 2), e.z}))
          lo -= 2;
        while (hi < kSpan && box_free(world, {e.x + ax * (hi + 2), e.y + ay * (hi + 2), e.z}))
          hi += 2;
        // A room open past kSpan on either side is no narrow way: the floor found stays.
        const float mid = lo > -kSpan && hi < kSpan ? (lo + hi) * 0.5f : 0.0f;
        const Vec3f m{e.x + ax * mid, e.y + ay * mid, q.z};
        const HullTrace mt = player_trace(world, m, {m.x, m.y, f.z - kRise - 1});
        if (mt.startsolid || mt.fraction == 1 || mt.plane.normal.z < kFloorNormal) continue;
        const Vec3f t = mt.endpos;
        int32_t ti = 0, tj = 0;
        if (!c.at(t, ti, tj) || c.known(t, kRise)) break;
        if (nav_floor_in_void(world, t, unsealed)) break;
        col_floors[c.of(ti, tj)].push_back(t);
        todo.push_back(t);
        added++;
        break;
      }
    }
  }
  return added + add_ledges(world, c, unsealed);
}

}  // namespace ge::shooterbots
