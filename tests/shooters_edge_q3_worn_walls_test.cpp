// Quake III Arena's players under another game's physics (`cr_physics`) at a wall: Quake's and
// Quake II's trace rules let a box that rests against a wall a hair into it, and a body that did
// not step out again stood there for good. Here he runs along a wall, pressed into it and hopping,
// and into the corner at its end and out of it.
//
// ge:summary Tests that a player under cr_physics q1 or q2 never sticks to a wall he runs along
// ge:keywords test q3 cr_physics sv_physics wall stuck frozen start-solid leave_solid corner hop
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace pf = shooters_edge::profiles;
namespace sh = ge::shooter;

namespace {

// A long hall, 176 wide between its walls.
br::Map hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi));
  };
  box(-16, -16, -16, 4096, 192, 0);
  box(-16, -16, 0, 4096, 0, 256);
  box(-16, 176, 0, 4096, 192, 256);
  box(-16, 0, 0, 0, 176, 256);
  box(4080, 0, 0, 4096, 176, 256);
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK_MSG(br::write_brush_world(world, &bytes, &error, br::Family::v46), error);
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  return map;
}

struct Player {
  br::BrushTracer tracer;
  gc::Q3BrushWorld world;
  const pf::Q3Physics* worn;
  gc::Q3PlayerState ps;

  Player(const br::Map& map, std::string_view physics, sh::Vec3f at)
      : tracer(map, sh::collision_set(physics)->trace_rules),
        worn(pf::q3_physics_as(physics)),
        ps(gc::q3_spawn_state(at)) {
    world.tracer = &tracer;
  }
  void step(double yaw, bool jump) {
    gc::Q3Move m;
    m.feel = worn->feel;
    m.collision = sh::collision_by_number(worn->collision);
    m.cmd.server_time = ps.command_time + 8;
    m.cmd.angles[1] = int(std::floor(yaw * 65536 / 360 + 0.5)) & 0xffff;
    m.cmd.forward_move = 127;
    m.cmd.up_move = jump ? int8_t{127} : int8_t{0};
    gc::q3_move(ps, m, world.world());
  }
  bool in_solid() {
    const float lo[3] = {-15, -15, -24}, hi[3] = {15, 15, 32};
    return tracer.trace(ps.origin, ps.origin, lo, hi, gc::kQ3MaskPlayerSolid).start_solid;
  }
};

}  // namespace

TEST(a_box_a_hair_inside_a_wall_steps_out_and_runs_on) {
  const br::Map map = hall();
  for (const std::string_view physics : {"q1", "q2"}) {
    // 0.02 into the wall at y 0: where a slide along it may leave him.
    Player p(map, physics, {200, 14.98f, 24.03125f});
    CHECK(p.in_solid());
    for (int i = 0; i < 125; i++) p.step(0, false);
    CHECK(!p.in_solid());
    CHECK_MSG(p.ps.origin[0] > 400, std::string(physics) + " x " + std::to_string(p.ps.origin[0]));
    CHECK(p.ps.origin[1] < 15.2f);  // set beside the wall, not thrown off it
  }
}

TEST(a_player_pressed_along_a_wall_and_into_its_corner_never_sticks) {
  const br::Map map = hall();
  for (const std::string_view physics : {"q1", "q2"})
    for (const bool hops : {false, true})
      for (int into = 1; into < 60; into += 4) {
        Player p(map, physics, {100, 40, 24.03125f});
        int held = 0, most = 0;
        for (int i = 0; i < 500; i++) {  // along the wall at y 0, `into` degrees into it
          const bool ground = p.ps.ground_entity != gc::kQ3EntityNone;
          p.step(-into, hops && ground && i % 2 == 0);
          held = p.in_solid() ? held + 1 : 0;
          most = std::max(most, held);
        }
        const std::string what = std::string(physics) + (hops ? " hopping " : " running ") +
                                 std::to_string(into) + " degrees in";
        CHECK_MSG(most <= 1, what + ": in solid for " + std::to_string(most) + " commands");
        CHECK_MSG(p.ps.origin[0] > 300, what + ": x " + std::to_string(p.ps.origin[0]));
        for (int i = 0; i < 800; i++) p.step(225, false);  // back into the corner at 0 0
        const float corner = p.ps.origin[0];
        for (int i = 0; i < 125; i++) p.step(45, false);  // and out of it
        CHECK_MSG(p.ps.origin[0] > corner + 100, what + ": did not leave the corner");
      }
}
