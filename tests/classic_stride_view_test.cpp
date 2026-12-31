// The stride view any classic game can draw (games/shooters_edge/classic/stride_view.hpp): the
// clock that turns with the speed and waits in the air, the bob on each foot, the run's tilt, the
// held weapon's sway, and Quake III Arena's own view drawn by it.
//
// ge:summary Tests the stride view: the stride clock, the bob, the run tilt, the gun sway
// ge:keywords stride-view stride-clock view-bob run-tilt gun-sway v_stride test
// ge:skill classic camera
#include "check.hpp"
#include "shooters_edge/classic/stride_view.hpp"
#include "shooters_edge/games/q3/defs/q3_held.hpp"
#include "shooters_edge/games/q3/defs/q3_view.hpp"

namespace {

namespace gc = ge::classic;

TEST(the_clock_turns_with_the_gait_waits_in_the_air_and_stops_standing) {
  gc::StrideClock c;
  c.step(100, 320, true, false, false);  // running: 0.4 a millisecond
  CHECK(c.cycle() == 40);
  c.step(100, 320, false, false, false);  // in the air: it waits
  CHECK(c.cycle() == 40);
  c.step(100, 100, true, true, false);  // crouched: 0.5
  CHECK(c.cycle() == 90);
  c.step(100, 100, true, false, true);  // walking: 0.3
  CHECK(c.cycle() == 120);
  c.step(500, 320, true, false, false);  // past a whole stride it wraps
  CHECK(c.cycle() == (120 + 200) % 256);
  c.step(16, 4, true, false, false);  // standing: back to the start
  CHECK(c.cycle() == 0 && c.place == 0);
}

TEST(the_stride_lifts_the_eye_and_rocks_to_one_side_then_the_other) {
  gc::StrideIn in;
  in.velocity = {0, 320, 0};  // sideways to a view looking along +x: no run pitch
  in.view_angles = {0, 0, 0};
  in.cycle = 64;  // the middle of a step
  const gc::StrideFeel feel;
  const gc::StrideMotion a = gc::stride_motion(in, feel);
  CHECK(a.lift > 0 && a.lift <= 6);
  in.cycle = 64 + 128;  // the other foot
  const gc::StrideMotion b = gc::stride_motion(in, feel);
  CHECK(a.lift == b.lift && a.angles.x == b.angles.x);
  // The roll is the run's lean plus the step's, which changes sides with the foot.
  const float lean = -320 * feel.run_roll;  // a strafe toward +y is to the left of +x
  CHECK(a.angles.z - lean > 0 && b.angles.z - lean < 0);
  // At a foot's fall nothing of the step shows.
  in.cycle = 0;
  const gc::StrideMotion c = gc::stride_motion(in, feel);
  CHECK(c.lift == 0 && c.angles.x == 0);
}

TEST(quake_iiis_view_and_its_weapon_are_the_stride_views) {
  gc::Q3ViewIn q;
  q.velocity = {250, -90, 0};
  q.view_angles = {10, 30, 0};
  q.bob_cycle = 200;
  q.crouched = true;
  const gc::Q3ViewMotion m = gc::q3_view_motion(q, {});
  gc::StrideIn in;
  in.velocity = q.velocity;
  in.view_angles = q.view_angles;
  in.cycle = q.bob_cycle;
  in.crouched = true;
  const gc::StrideMotion s = gc::stride_motion(in, {});
  CHECK_BITS(m.angles.x, s.angles.x);
  CHECK_BITS(m.angles.z, s.angles.z);
  CHECK_BITS(m.lift, s.lift);
  const auto held = gc::q3_held_sway(266, 77, 1234);
  const auto sway = gc::stride_gun_sway(266, 77, 1234);
  for (int k = 0; k < 3; ++k) CHECK_BITS(held[size_t(k)], sway[size_t(k)]);
}

}  // namespace
