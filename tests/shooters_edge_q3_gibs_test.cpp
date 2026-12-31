// THE PIECES OF A BODY BURST APART IN QUAKE III ARENA, with no drawing: the ten thrown, a
// piece's fall on its leg, its bounce off a floor and a wall, its rest, the pit that takes it,
// when it drips and how it sinks at its end.
//
// ge:summary Test: Quake III's gibs thrown, falling, bouncing, resting, lost, dripping, sinking
// ge:keywords test q3 gibs q3_gibs_thrown q3_gib_step q3_gib_shown q3_gib_drips bounce rest
// ge:skill shooter render testing
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/client/q3_gibs.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sc = shooters_edge::client;
using ge::shooter::Vec3f;

bool near(float a, float b, float within = 1e-3f) { return std::fabs(a - b) <= within; }

// A floor (its top at z 0) and a wall to its south (its face at y 0), and over the floor's east
// half (x from 256) a space where nothing may lie.
br::Map hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const float floor_lo[3] = {0, -16, -16}, floor_hi[3] = {512, 384, 0};
  const float wall_lo[3] = {0, -16, 0}, wall_hi[3] = {512, 0, 256};
  const float pit_lo[3] = {256, 0, -8}, pit_hi[3] = {512, 384, 64};
  world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
  world.models[0].push_back(br::box_brush(wall_lo, wall_hi));
  world.models[0].push_back(br::box_brush(pit_lo, pit_hi, int32_t(gc::kQ3NoDrop)));
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(world, &bytes, &error, br::Family::v46));
  CHECK(br::read_bsp(bytes, &map, &error));
  return map;
}

sc::Q3Gib dropped(const Vec3f& from, const Vec3f& speed, int32_t at_ms) {
  sc::Q3Gib gib;
  gib.from = gib.seen = from;
  gib.speed = speed;
  gib.since_ms = gib.seen_ms = at_ms;
  gib.ends_ms = at_ms + 6000;
  return gib;
}

}  // namespace

TEST(ten_pieces_are_thrown_a_head_first_each_its_own_way) {
  const Vec3f at{100, 200, 300};
  const auto pieces = sc::q3_gibs_thrown(at, 1000, 7);
  CHECK(pieces.size() == size_t{10});
  CHECK(pieces[0].part == sc::Q3GibPart::skull || pieces[0].part == sc::Q3GibPart::brain);
  const sc::Q3GibPart rest[9] = {
      sc::Q3GibPart::abdomen,   sc::Q3GibPart::arm,  sc::Q3GibPart::chest,
      sc::Q3GibPart::fist,      sc::Q3GibPart::foot, sc::Q3GibPart::forearm,
      sc::Q3GibPart::intestine, sc::Q3GibPart::leg,  sc::Q3GibPart::leg};
  for (size_t n = 0; n < 9; ++n) CHECK(pieces[n + 1].part == rest[n]);
  for (const sc::Q3Gib& gib : pieces) {
    CHECK(gib.from == at && gib.seen == at);
    CHECK(gib.since_ms == 1000 && gib.seen_ms == 1000);
    CHECK(std::fabs(gib.speed.x) <= 250 && std::fabs(gib.speed.y) <= 250);
    CHECK(gib.speed.z >= 0 && gib.speed.z <= 500);
    CHECK(gib.ends_ms >= 6000 && gib.ends_ms < 9000);
    CHECK(!gib.resting && !gib.stained);
  }
  CHECK(!(pieces[1].speed == pieces[2].speed));
  // The same seed throws the same; another does not; either head turns up.
  const auto again = sc::q3_gibs_thrown(at, 1000, 7);
  CHECK(again[4].speed == pieces[4].speed && again[4].ends_ms == pieces[4].ends_ms);
  bool skull = false, brain = false, other = false;
  for (uint32_t seed = 0; seed < 64; ++seed) {
    const auto more = sc::q3_gibs_thrown(at, 1000, seed);
    skull = skull || more[0].part == sc::Q3GibPart::skull;
    brain = brain || more[0].part == sc::Q3GibPart::brain;
    other = other || !(more[4].speed == pieces[4].speed);
  }
  CHECK(skull && brain && other);
  CHECK(std::string(sc::q3_gib_model(sc::Q3GibPart::forearm)) == "models/gibs/forearm.md3");
}

TEST(a_piece_falls_on_its_leg_and_clear_flight_is_seen_where_the_leg_has_it) {
  sc::Q3Gib gib = dropped({0, 0, 100}, {100, -40, 200}, 1000);
  const Vec3f half = sc::q3_gib_on_leg(gib, 1500);
  CHECK(near(half.x, 50) && near(half.y, -20) && near(half.z, 100 + 100 - 0.5f * 800 * 0.25f));
  const Vec3f speed = sc::q3_gib_speed(gib, 1500);
  CHECK(near(speed.x, 100) && near(speed.y, -40) && near(speed.z, -200));
  // With nothing in its way it is seen there.
  const sc::Q3GibStep step = sc::q3_gib_step(gib, nullptr, 1500);
  CHECK(step.flew && !step.struck && !step.lost);
  CHECK(gib.seen == half && gib.seen_ms == 1500 && gib.since_ms == 1000);
}

TEST(a_piece_bounces_off_a_floor_and_a_wall_and_rests_when_it_lands_slowly) {
  const br::Map map = hall();
  br::BrushTracer world(map);
  // Let go 100 units over the floor: clear for 400 ms, through the floor by 600.
  sc::Q3Gib gib = dropped({128, 192, 100}, {0, 0, 0}, 0);
  CHECK(sc::q3_gib_step(gib, &world, 400).flew);
  CHECK(near(gib.seen.z, 36));
  const sc::Q3GibStep struck = sc::q3_gib_step(gib, &world, 600);
  CHECK(struck.struck && struck.first && !struck.flew && !struck.lost);
  CHECK(near(struck.at.z, 0, 0.2f) && near(struck.facing.z, 1));
  // That frame it stays where it was seen; the next leg leaves the floor from this frame's time
  // at six tenths of the speed it struck with (490 ms into its fall, to the whole millisecond).
  CHECK(near(gib.seen.z, 36) && gib.seen_ms == 600);
  CHECK(gib.since_ms == 600 && near(gib.from.z, struck.at.z));
  CHECK(near(gib.speed.z, 0.6f * 800 * 0.49f, 2.0f) && !gib.resting && gib.stained);
  const sc::Q3GibStep up = sc::q3_gib_step(gib, &world, 700);
  CHECK(up.flew && gib.seen.z > 15);
  // Its second landing stains nothing more.
  sc::Q3GibStep later;
  for (int32_t ms = 800; ms <= 3000 && !later.struck; ms += 50) {
    later = sc::q3_gib_step(gib, &world, ms);
  }
  CHECK(later.struck && !later.first);

  // Let go two units up, it lands with too little left to leave the floor again.
  sc::Q3Gib slow = dropped({128, 192, 2}, {0, 0, 0}, 0);
  CHECK(sc::q3_gib_step(slow, &world, 50).flew);
  const sc::Q3GibStep landed = sc::q3_gib_step(slow, &world, 100);
  CHECK(landed.struck && slow.resting && slow.speed.z < 40);
  const Vec3f lies = slow.seen;
  const sc::Q3GibStep still = sc::q3_gib_step(slow, &world, 500);
  CHECK(!still.flew && !still.struck && !still.lost && slow.seen == lies);

  // A wall turns it back and never holds it, however slowly it comes off.
  sc::Q3Gib thrown = dropped({128, 50, 100}, {0, -500, 0}, 0);
  const sc::Q3GibStep wall = sc::q3_gib_step(thrown, &world, 120);
  CHECK(wall.struck && near(wall.facing.y, 1) && near(wall.at.y, 0, 0.2f));
  CHECK(near(thrown.speed.y, 300, 0.01f) && thrown.speed.z < 0 && !thrown.resting);
}

TEST(a_piece_that_lands_where_nothing_may_lie_is_lost) {
  const br::Map map = hall();
  br::BrushTracer world(map);
  sc::Q3Gib gib = dropped({400, 192, 2}, {0, 0, 0}, 0);
  CHECK(sc::q3_gib_step(gib, &world, 50).flew);
  const sc::Q3GibStep step = sc::q3_gib_step(gib, &world, 100);
  CHECK(step.lost && !step.struck && !gib.stained);
}

TEST(a_piece_drips_every_150_ms_of_the_clock_and_sinks_at_its_end) {
  const sc::Q3GibDrips some = sc::q3_gib_drips(100, 460);
  CHECK(some.first == 150 && some.to_ms == 460);
  // A moment on the step itself belongs to the frame that reaches it.
  CHECK(sc::q3_gib_drips(149, 150).first == 150);
  CHECK(sc::q3_gib_drips(150, 290).first == 300);

  sc::Q3Gib gib = dropped({0, 0, 10}, {0, 0, 0}, 3000);
  gib.resting = true;
  CHECK(near(sc::q3_gib_shown(gib, 7999).z, 10));
  CHECK(near(sc::q3_gib_shown(gib, 8500).z, 2));
  CHECK(near(sc::q3_gib_shown(gib, 9000).z, -6));
  // One still in the air at its end is drawn where it is.
  gib.resting = false;
  CHECK(near(sc::q3_gib_shown(gib, 8500).z, 10));
}

TEST(a_shot_throws_its_shells_from_the_breech) {
  const Vec3f at{100, 200, 24};
  // Looking along +x: ahead is +x, the right is -y.
  const sc::Q3Shells none =
      sc::q3_shells_thrown(gc::kQ3Railgun, at, {0, 0, 0}, 1000, 2500, false, 7);
  CHECK(none.count == 0u);
  CHECK(sc::q3_shells_thrown(gc::kQ3Machinegun, at, {0, 0, 0}, 1000, 0, false, 7).count == 0u);
  for (uint32_t seed = 1; seed < 40; ++seed) {
    const sc::Q3Shells mg =
        sc::q3_shells_thrown(gc::kQ3Machinegun, at, {0, 0, 0}, 1000, 2500, false, seed);
    CHECK(mg.count == 1u);
    const sc::Q3Gib& one = mg.shells[0];
    CHECK(one.part == sc::Q3GibPart::machinegun_shell);
    CHECK(near(one.from.x, 108) && near(one.from.y, 196) && near(one.from.z, 48));
    CHECK(near(one.speed.x, 0) && one.speed.y <= -10 && one.speed.y >= -90);
    CHECK(one.speed.z >= 50 && one.speed.z <= 150);
    CHECK(one.ends_ms >= 3500 && one.ends_ms < 3500 + 625);
    CHECK(one.since_ms <= 1000 && one.since_ms >= 985);
    CHECK(near(one.kept, 0.4f) && one.stained);
    const sc::Q3Shells sg =
        sc::q3_shells_thrown(gc::kQ3Shotgun, at, {0, 0, 0}, 1000, 2500, false, seed);
    CHECK(sg.count == 2u);
    CHECK(sg.shells[0].speed.y >= 30 && sg.shells[0].speed.y <= 50);    // to the left
    CHECK(sg.shells[1].speed.y <= -30 && sg.shells[1].speed.y >= -50);  // to the right
    CHECK(sg.shells[0].speed.x >= 0 && sg.shells[0].speed.x <= 120);
    CHECK(near(sg.shells[0].from.y, 200) && near(sg.shells[0].kept, 0.3f));
    CHECK(sg.shells[0].ends_ms >= 8500 && sg.shells[0].ends_ms < 11000);
    // Under water: a tenth of the speed, and the machinegun's a tenth of its bounce.
    const sc::Q3Shells wet =
        sc::q3_shells_thrown(gc::kQ3Machinegun, at, {0, 0, 0}, 1000, 2500, true, seed);
    CHECK(wet.shells[0].speed.z <= 15 && near(wet.shells[0].kept, 0.04f));
  }
}

TEST(a_shell_turns_while_it_flies_and_lies_as_it_fell) {
  sc::Q3Shells mg =
      sc::q3_shells_thrown(gc::kQ3Machinegun, {0, 0, 0}, {0, 0, 0}, 1000, 2500, false, 3);
  sc::Q3Gib& shell = mg.shells[0];
  const Vec3f lay = sc::q3_gib_turned(shell);
  CHECK(lay.x >= 0 && lay.x <= 31 && lay.y >= 0 && lay.y <= 31);
  CHECK(sc::q3_gib_step(shell, nullptr, 1500).flew);
  const Vec3f turned = sc::q3_gib_turned(shell);
  CHECK(near(turned.x, lay.x + 1) && near(turned.y, lay.y + 0.5f) && near(turned.z, lay.z));
}
