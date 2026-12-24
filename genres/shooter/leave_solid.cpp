// THE WAY OUT OF A SOLID (collision.hpp's `leave_solid`): the places tried round a box a trace let
// a hair into a wall, the nearest first.
//
// ge:summary The way out of a solid for a body that wears another game's collision set
// ge:keywords leave_solid stuck frozen wall start-solid unstick nudge free-place collision-set
// ge:skill shooter move
// ge:test tests/shooters_edge_q3_worn_walls_test.cpp
#include "shooter/collision.hpp"

namespace ge::shooter {

bool leave_solid(CollideBody& b) {
  const auto held = [&](Vec3f at) { return b.sweep(at, at).start_solid; };
  if (!held(b.origin)) return true;
  // One wall is left straight away from it, a corner between two along both ways at once.
  constexpr Vec3f kWays[] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},   {0, -1, 0}, {1, 1, 0},
                             {1, -1, 0}, {-1, 1, 0}, {-1, -1, 0}, {0, 0, 0}};
  const Vec3f sunk = b.origin;
  for (const float far : {0.0625f, 0.125f})
    for (const float rise : {0.0f, 1.0f, -1.0f})
      for (const Vec3f& way : kWays) {
        const Vec3f at = mad(sunk, far, {way.x, way.y, rise});
        if (held(at)) continue;
        b.origin = at;
        return true;
      }
  return false;
}

}  // namespace ge::shooter
