// The nav's floor columns (nav_columns.hpp): the floors down a grid column, the pockets beside it
// and the pockets merged into the grid's floors.
//
// ge:summary The nav's floor columns: the floors down a grid column and the pockets beside it
// ge:keywords nav column_floors floor-column pocket escape-pod slot nav_merge_pockets
// ge:skill shooterbots bots
// ge:test tests/shooterbots_nav_test.cpp
#include "shooterbots/nav_columns.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "shooter/brush_hull.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots {

using ge::shooter::box_free;
using ge::shooter::HullTrace;
using ge::shooter::kPlayerMaxs;
using ge::shooter::kPlayerMins;
using ge::shooter::MoveWorld;
using ge::shooter::player_trace;
using ge::shooter::Vec3f;

constexpr float kFloorNormal = kNavFloorNormal;

namespace {

constexpr float kPocketDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

}  // namespace

// Whether a player's box passes from `a` to `b` (both standing, a step up allowed): the same open
// floor, no wall between.
bool open_between(const MoveWorld& world, Vec3f a, Vec3f b) {
  const float up = std::max(a.z, b.z) + 1;
  const HullTrace tr = player_trace(world, {a.x, a.y, up}, {b.x, b.y, up});
  return !tr.startsolid && tr.fraction >= 1;
}

// The floors down one grid column at (x, y), top first; with `pockets`, the floors of the pockets
// beside it too (`kPocketSlide`), kept apart for the caller to weigh against its neighbours'.
void column_floors(const MoveWorld& world, float x, float y, float top, float bottom,
                   std::vector<Vec3f>& out, std::vector<Vec3f>* pockets) {
  out.clear();
  if (pockets != nullptr) pockets->clear();
  float z = top;
  float slide_below = top + 1;  // no slide again above a pocket's floor already found
  while (z > bottom) {
    Vec3f start{x, y, z};
    if (!box_free(world, start)) {
      // A POCKET (`kPocketSlide`): the box free a slide off the column, not on it.
      bool slid = false;
      Vec3f past{};  // on along the slide, where it was needed: a wall before it makes a slot
      for (const float d : pockets != nullptr && z < slide_below
                               ? std::span<const float>(kPocketSlide)
                               : std::span<const float>{})
        for (const auto& dir : kPocketDirs)
          if (!slid && box_free(world, {x + dir[0] * d, y + dir[1] * d, z})) {
            start = {x + dir[0] * d, y + dir[1] * d, z};
            past = {start.x + dir[0] * kPocketPast, start.y + dir[1] * kPocketPast, z};
            slid = true;
          }
      if (!slid) {
        z -= kScanStep;
        continue;
      }
      // The pocket's floor is kept; the column's own scan goes on down as it would have.
      const HullTrace tr = player_trace(world, start, {start.x, start.y, bottom});
      if (!tr.startsolid && tr.fraction < 1 && tr.plane.normal.z >= kFloorNormal &&
          player_trace(world, start, past).fraction < 1)
        pockets->push_back(tr.endpos);
      slide_below = tr.startsolid || tr.fraction == 1 ? bottom : tr.endpos.z;
      z -= kScanStep;
      continue;
    }
    const HullTrace tr = player_trace(world, start, {x, y, bottom});
    if (tr.startsolid || tr.fraction == 1) break;
    if (tr.plane.normal.z >= kFloorNormal) out.push_back(tr.endpos);
    // Below this floor: past the player's box under it, then scan for free space again.
    z = tr.endpos.z - (kPlayerMaxs.z - kPlayerMins.z) - 1;
  }
}

bool ride_column(const NavGraph& g, const NavMover& m, size_t rest, float& x, float& y) {
  const float snug = 0.5f * g.set.spacing;  // a top this little wider than the box is narrow
  const auto room = [&](float lo, float hi, float half) {
    return hi - lo >= 2 * half + snug ? half : 0;
  };
  const float in_x = room(m.absmin.x, m.absmax.x, kPlayerMaxs.x);
  const float in_y = room(m.absmin.y, m.absmax.y, kPlayerMaxs.y);
  const auto on_top = [&](float px, float py, float ix, float iy) {
    return px - m.absmin.x >= ix && m.absmax.x - px >= ix && py - m.absmin.y >= iy &&
           m.absmax.y - py >= iy;
  };
  if (on_top(x, y, in_x, in_y)) return true;
  if (!on_top(x, y, 0, 0)) return false;
  for (size_t n = 0; n < rest; n++) {
    const NavNode& other = g.nodes[n];
    if (other.mover == m.ent && other.origin.z >= m.absmin.z &&
        on_top(other.origin.x, other.origin.y, in_x, in_y))
      return false;
  }
  x = std::clamp(x, m.absmin.x + in_x, m.absmax.x - in_x);
  y = std::clamp(y, m.absmin.y + in_y, m.absmax.y - in_y);
  return true;
}

bool ride_inward(const NavMover& m, float& x, float& y) {
  constexpr float kClear = 4;  // units off the shaft's wall (a mover's box is a unit wide of it)
  const auto in = [](float v, float lo, float hi, float half) {
    return hi - lo >= 2 * (half + kClear) ? std::clamp(v, lo + half + kClear, hi - half - kClear)
                                          : v;
  };
  const float ix = in(x, m.absmin.x, m.absmax.x, kPlayerMaxs.x);
  const float iy = in(y, m.absmin.y, m.absmax.y, kPlayerMaxs.y);
  const bool moved = ix != x || iy != y;
  x = ix;
  y = iy;
  return moved;
}

bool ride_under(std::span<const NavMover> movers, const NavMover& m, Vec3f at) {
  if (at.z >= m.absmin.z) return false;
  if (at.z + kPlayerMaxs.z <= m.absmin.z) return true;
  return std::any_of(movers.begin(), movers.end(), [&](const NavMover& o) {
    return o.ent != m.ent && ridden(o) && o.absmin.z < m.absmin.z && at.x >= o.absmin.x &&
           at.x <= o.absmax.x && at.y >= o.absmin.y && at.y <= o.absmax.y;
  });
}

void nav_merge_pockets(const MoveWorld& world, int32_t cols, int32_t rows,
                       const std::vector<std::pair<size_t, Vec3f>>& pockets,
                       std::vector<std::vector<Vec3f>>& col_floors, float chain) {
  std::vector<std::vector<Vec3f>> laid(chain > 0 ? col_floors.size() : 0);  // the pockets kept
  auto col_of = [&](int32_t i, int32_t j) {
    return static_cast<size_t>(i) * static_cast<size_t>(rows) + static_cast<size_t>(j);
  };
  for (const auto& [c, p] : pockets) {
    const int32_t ci = static_cast<int32_t>(c / static_cast<size_t>(rows));
    const int32_t cj = static_cast<int32_t>(c % static_cast<size_t>(rows));
    bool known = false;
    for (int32_t di = -1; di <= 1 && !known; di++)
      for (int32_t dj = -1; dj <= 1 && !known; dj++) {
        const int32_t ni = ci + di, nj = cj + dj;
        if (ni < 0 || nj < 0 || ni >= cols || nj >= rows) continue;
        for (const Vec3f f : col_floors[col_of(ni, nj)]) {
          if (known || std::fabs(f.z - p.z) >= 8) continue;
          const float dx = f.x - p.x, dy = f.y - p.y;
          if (chain > 0 && dx * dx + dy * dy > chain * chain &&
              std::ranges::any_of(laid[col_of(ni, nj)],
                                  [&](Vec3f q) { return q.x == f.x && q.y == f.y && q.z == f.z; }))
            continue;
          known = open_between(world, f, p);
        }
      }
    if (known) continue;
    std::vector<Vec3f>& at = col_floors[c];
    at.push_back(p);
    if (chain > 0) laid[c].push_back(p);
    std::sort(at.begin(), at.end(), [](Vec3f a, Vec3f b) { return a.z > b.z; });
  }
}

bool room_to_run_up(const MoveWorld& world, Vec3f from, Vec3f to, float dist, float step) {
  Vec3f dir{from.x - to.x, from.y - to.y, 0};
  if (normalize(dir) == 0) return false;
  const Vec3f over = from + Vec3f{0, 0, step}, back = mad(over, dist, dir);
  if (step > 0 && player_trace(world, from, over).fraction < 1) return false;
  const HullTrace along = player_trace(world, over, back);
  if (along.fraction < 1 || along.startsolid) return false;
  const HullTrace down = player_trace(world, back, {back.x, back.y, from.z - step - 2});
  return down.fraction < 1 && !down.startsolid && down.plane.normal.z >= kFloorNormal &&
         down.endpos.z >= from.z - step - 1 && down.endpos.z <= from.z + step + 1;
}

}  // namespace ge::shooterbots
