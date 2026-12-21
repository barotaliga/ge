// THE FIGHTER IN THE WATER (bot/brain/water.hpp): where a swimmer short of air finds air. Under a
// flooded way's ceiling the air is up a narrow gap to the side, not over the head: it is found
// there, through the water, and not past a wall or farther than the reach.
//
// ge:summary Tests where a swimmer short of air finds air: up, or up a gap to the side
// ge:keywords test water air air_near drowning gap ceiling
// ge:skill bots testing
#include "bot/brain/water.hpp"
#include "check.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

struct Box {
  sh::Vec3f lo, hi;
  int contents;
};

// Water under z 0 with a solid ceiling from z -64 up, but for a gap 64 wide at x 48..112 whose
// water ends at z -32 with air over it; a wall at x -40 when `walled`. The first box holding a
// point names its contents; outside every box it is air.
struct World {
  float gap_x;
  bool walled;
  int operator()(sh::Vec3f p) const {
    const Box boxes[] = {
        {{-40, -512, -256}, {-32, 512, 400}, walled ? sh::kContentsSolid : sh::kContentsWater},
        {{gap_x, -32, -64}, {gap_x + 64, 32, -32}, sh::kContentsWater},
        {{gap_x, -32, -32}, {gap_x + 64, 32, 400}, sh::kContentsEmpty},
        {{-512, -512, -64}, {512, 512, 400}, sh::kContentsSolid},
        {{-512, -512, -256}, {512, 512, -64}, sh::kContentsWater}};
    for (const Box& b : boxes)
      if (p.x >= b.lo.x && p.x <= b.hi.x && p.y >= b.lo.y && p.y <= b.hi.y && p.z >= b.lo.z &&
          p.z <= b.hi.z)
        return b.contents;
    return sh::kContentsEmpty;
  }
};

}  // namespace

TEST(air_up_a_gap_beside_the_ceiling_is_found) {
  sh::Vec3f at;
  CHECK(sb::air_near(World{48, false}, {0, 0, -100}, at));
  CHECK(at.x >= 48 && at.x <= 112 && at.z > -32);
}

TEST(air_straight_up_is_found_first) {
  sh::Vec3f at;
  CHECK(sb::air_near(World{-32, false}, {0, 0, -100}, at));
  CHECK(at.x == 0 && at.y == 0 && at.z > -32);
}

TEST(no_air_past_a_wall_or_beyond_the_reach) {
  sh::Vec3f at;
  CHECK(!sb::air_near(World{-160, true}, {0, 0, -100}, at));  // the gap behind the wall
  CHECK(!sb::air_near(World{300, false}, {0, 0, -100}, at));  // out of reach
}
