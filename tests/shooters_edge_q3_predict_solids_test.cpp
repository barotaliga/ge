// What a Quake III Arena client's own moves collide with (games/q3/net/q3_predict_solids.hpp), over
// the recorded matches' hall: another player's packed box and a door leaf stop a trace where
// the snapshot has them, the player's own entity does not, a leaf slid away is out of the way,
// a lift on its way carries by as far as its path goes on, and a player walking at another is
// stopped short of him by the move itself.
//
// ge:summary Test: the doors, lifts and other players a predicting Quake III Arena client meets
// ge:keywords test q3 prediction solids packed-box door lift carries other-players
// ge:skill net shooter testing
#include <memory>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_entity.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_predict_solids.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace cn = shooters_edge::net;

constexpr int32_t kNow = 5000;

// The hall (1024 square about the origin, floor at 0) and a snapshot to put entities in.
struct Seen {
  std::unique_ptr<sv::Q3ScenarioHall> hall;
  cn::Q3ServerStream stream;
  cn::Q3Snapshot snap;
  cn::Q3SolidWorld world;

  Seen() {
    std::string error;
    hall = sv::q3_scenario_hall(&error);
    CHECK_MSG(hall != nullptr, error);
    if (hall) world.map = sv::q3_brush_collide(*hall->tracer);
    snap.valid = true;
    snap.server_time = kNow;
  }
  cn::Q3EntityState& add(int32_t number) {
    cn::Q3EntityState& e = stream.entities[size_t(snap.entity_count++)];
    e = {};
    e.number = number;
    return e;
  }
  // Another player standing with his feet on `feet`: 15 wide each way, 24 below, 32 above.
  void player(int32_t number, sh::Vec3f feet) {
    cn::Q3EntityState& e = add(number);
    e.pos.kind = gc::kQ3TrInterpolate;
    gc::q3_put(e.pos.base, {feet.x, feet.y, feet.z + 24});
    e.solid = ((32 + 32) << 16) | (24 << 8) | 15;
  }
  // The west leaf of the hall's door (16 thick at y 440, 128 high) moved by `by`, going on at
  // `rate` units a second.
  void leaf(int32_t number, sh::Vec3f by, sh::Vec3f rate) {
    cn::Q3EntityState& e = add(number);
    e.solid = sv::kQ3SolidBrushModel;
    e.model = 3;
    e.pos.kind = rate == sh::Vec3f{} ? gc::kQ3TrStationary : gc::kQ3TrLinear;
    e.pos.time = kNow;
    gc::q3_put(e.pos.base, by);
    gc::q3_put(e.pos.delta, rate);
  }
  int read(int32_t self) { return cn::q3_solids_from(stream, snap, self, world.solids); }
  gc::Q3Trace box(sh::Vec3f from, sh::Vec3f to, int32_t pass) {
    const gc::Q3World w = world.world();
    return w.trace(w.ctx, from, {-15, -15, -24}, {15, 15, 32}, to, pass, gc::kQ3MaskPlayerSolid);
  }
};

}  // namespace

TEST(another_players_box_stops_the_trace_and_ones_own_does_not) {
  Seen s;
  if (!s.hall) return;
  s.player(1, {200, 0, 0});
  s.player(0, {0, 0, 0});  // the player himself, as the snapshot has him
  CHECK(s.read(0) == 1 && s.world.solids[0].number == 1);
  const gc::Q3Trace t = s.box({0, 0, 24}, {400, 0, 24}, 0);
  // Two boxes 15 wide meet 30 apart.
  CHECK_MSG(t.entity == 1 && t.end.x <= 170 && t.end.x > 169.8f, std::to_string(t.end.x));
  // Nobody there: the way is clear to the hall's far side.
  s.snap.entity_count = 0;
  CHECK(s.read(0) == 0);
  CHECK(s.box({0, 0, 24}, {400, 0, 24}, 0).fraction == 1);
}

TEST(a_door_leaf_is_solid_where_the_snapshot_has_it) {
  Seen s;
  if (!s.hall) return;
  s.leaf(80, {}, {});
  CHECK(s.read(0) == 1 && s.world.solids[0].brushes);
  gc::Q3Trace t = s.box({-32, 380, 24}, {-32, 480, 24}, 0);
  CHECK_MSG(t.entity == 80 && t.end.y < 440 - 15 && t.end.y > 440 - 15.2f, std::to_string(t.end.y));
  CHECK(!cn::q3_solid_moves(s.world, 80));
  // Slid up out of the doorway.
  s.snap.entity_count = 0;
  s.leaf(80, {0, 0, 200}, {});
  s.read(0);
  CHECK(s.box({-32, 380, 24}, {-32, 480, 24}, 0).fraction == 1);
}

TEST(a_brush_model_on_its_way_carries_by_what_its_path_goes_on) {
  Seen s;
  if (!s.hall) return;
  s.leaf(80, {0, 0, 10}, {0, 0, 100});
  s.read(0);
  CHECK(cn::q3_solid_moves(s.world, 80));
  const sh::Vec3f by = cn::q3_solid_carries(s.world, 80, kNow + 50);
  CHECK_MSG(by.x == 0 && by.y == 0 && by.z > 4.99f && by.z < 5.01f, std::to_string(by.z));
  CHECK(cn::q3_solid_carries(s.world, 81, kNow + 50) == sh::Vec3f{});
}

TEST(a_player_walking_at_another_is_stopped_short_of_him) {
  Seen s;
  if (!s.hall) return;
  s.player(1, {120, 0, 0});
  s.read(0);
  const gc::Q3World w = s.world.world();
  gc::Q3PlayerState ps = gc::q3_spawn_state({0, 0, 24.125f});
  ps.client = 0;
  for (int32_t t = 8; t <= 2000; t += 8) {
    gc::Q3Move move;
    move.cmd.server_time = t;
    move.cmd.forward_move = 127;
    gc::q3_move(ps, move, w);
  }
  // 320 units a second for two seconds would be far past him.
  CHECK_MSG(ps.origin[0] > 80 && ps.origin[0] < 90.01f, std::to_string(ps.origin[0]));
}
