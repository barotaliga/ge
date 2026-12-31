// Quake III Arena's view in motion (games/shooters_edge/games/q3/defs/q3_view.hpp): the stride, the
// run's tilt, a blow's kick going out and back, the dead view.
//
// ge:summary Tests Quake III Arena's view in motion: stride, run tilt, blow kick, dead view
// ge:keywords q3 view bob run-tilt damage-kick dead-view q3_view_motion q3_blow test
// ge:skill shooter camera
#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_view.hpp"

namespace {

namespace gc = ge::classic;

bool near(float a, float b) { return a - b < 1e-4f && b - a < 1e-4f; }

TEST(standing_still_moves_nothing) {
  const gc::Q3ViewMotion m = gc::q3_view_motion({}, {});
  CHECK(m.angles.x == 0 && m.angles.y == 0 && m.angles.z == 0 && m.lift == 0);
}

TEST(running_forward_tips_the_view_down_and_a_strafe_right_leans_right) {
  gc::Q3ViewFeel feel;
  feel.bob_pitch = feel.bob_roll = feel.bob_up = 0;
  feel.run_pitch = 0.01f, feel.run_roll = 0.02f;
  gc::Q3ViewIn in;
  in.velocity = {100, 0, 0};  // yaw 0 looks along +x
  gc::Q3ViewMotion m = gc::q3_view_motion(in, feel);
  CHECK(near(m.angles.x, 1.0f) && near(m.angles.z, 0));
  in.velocity = {0, -50, 0};  // +y is the left, so -y is the right
  m = gc::q3_view_motion(in, feel);
  CHECK(near(m.angles.x, 0) && near(m.angles.z, 1.0f));
}

TEST(the_stride_lifts_the_eye_nods_and_rocks_to_each_side) {
  gc::Q3ViewFeel feel;
  feel.run_pitch = feel.run_roll = 0;
  feel.bob_up = 0.01f, feel.bob_pitch = 0.001f, feel.bob_roll = 0.004f;
  gc::Q3ViewIn in;
  in.velocity = {0, 300, 0};
  in.bob_cycle = 64;  // mid step: the share is all but whole
  const gc::Q3ViewMotion one = gc::q3_view_motion(in, feel);
  CHECK(one.lift > 2.9f && one.lift <= 3.0f);
  CHECK(one.angles.x > 0.29f && one.angles.x <= 0.3f);
  CHECK(one.angles.z > 1.19f);
  in.bob_cycle = 64 | 128;  // the other foot rocks the other way
  const gc::Q3ViewMotion other = gc::q3_view_motion(in, feel);
  CHECK(near(other.angles.z, -one.angles.z) && near(other.lift, one.lift));
  // The eye rises at most 6 units however fast.
  in.velocity = {0, 2000, 0};
  CHECK(gc::q3_view_motion(in, feel).lift == 6.0f);
  // A slow walk nods as if at a run's speed; crouched, three times as far; the eye barely lifts.
  in.velocity = {0, 20, 0};
  in.bob_cycle = 64;
  const gc::Q3ViewMotion slow = gc::q3_view_motion(in, feel);
  CHECK(slow.angles.x > 0.19f && slow.lift < 0.21f);
  in.crouched = true;
  CHECK(near(gc::q3_view_motion(in, feel).angles.x, slow.angles.x * 3));
}

TEST(a_blow_kicks_out_in_a_tenth_and_comes_back_over_four_tenths) {
  // From straight ahead of a view looking along +x: 30 x 40/100 = 12, held to 10.
  const gc::Q3ViewKick b = gc::q3_blow(0, 0, 30, 100, {}, 1000);
  CHECK(b.at_ms == 1000);
  CHECK(near(b.pitch, 10) && near(b.roll, 0));
  gc::Q3ViewFeel still;
  still.run_pitch = still.run_roll = still.bob_pitch = still.bob_roll = still.bob_up = 0;
  gc::Q3ViewIn in;
  in.blow = b;
  const auto pitch_at = [&](int32_t t) {
    in.now_ms = t;
    return gc::q3_view_motion(in, still).angles.x;
  };
  CHECK(near(pitch_at(1000), 0));
  CHECK(near(pitch_at(1050), b.pitch * 0.5f));
  CHECK(near(pitch_at(1100), b.pitch));
  CHECK(near(pitch_at(1300), b.pitch * 0.5f));
  CHECK(near(pitch_at(1500), 0) && near(pitch_at(2000), 0));
}

TEST(a_blows_kick_grows_as_health_falls_and_is_held_to_its_bounds) {
  // No way known (a fall): it only pitches up, by the damage when health is low.
  CHECK(near(gc::q3_blow(255, 255, 7, 20, {}, 1).pitch, -7));
  CHECK(near(gc::q3_blow(255, 255, 7, 20, {}, 1).roll, 0));
  CHECK(near(gc::q3_blow(255, 255, 1, 20, {}, 1).pitch, -5));    // at least 5
  CHECK(near(gc::q3_blow(255, 255, 90, 20, {}, 1).pitch, -10));  // at most 10
  CHECK(near(gc::q3_blow(255, 255, 16, 80, {}, 1).pitch, -8));   // 16 x 40/80
  // From the right of a view looking along +x (yaw 270, byte 191): a roll, all but no pitch; from
  // the left the other way.
  const gc::Q3ViewKick right = gc::q3_blow(191, 0, 8, 20, {}, 1);
  CHECK(right.roll > 7.9f && right.pitch * right.pitch < 0.01f);
  const gc::Q3ViewKick left = gc::q3_blow(64, 0, 8, 20, {}, 1);
  CHECK(left.roll < -7.9f);
}

TEST(the_dead_view_lies_rolled_looking_up_toward_the_killer) {
  gc::Q3ViewIn in;
  in.dead = true;
  in.dead_yaw = 135;
  in.view_angles = {10, 20, 0};
  in.velocity = {300, 0, 0};
  in.bob_cycle = 64;
  const gc::Q3ViewMotion m = gc::q3_view_motion(in, {});
  CHECK(near(in.view_angles.x + m.angles.x, -15));
  CHECK(near(in.view_angles.y + m.angles.y, 135));
  CHECK(near(m.angles.z, 40) && m.lift == 0);
}

TEST(under_water_the_lens_breathes_a_degree_each_way_every_two_and_a_half_seconds) {
  CHECK(ge::classic::q3_wet_lens(0) == 0);
  CHECK(near(float(ge::classic::q3_wet_lens(0.625)), 1));        // a quarter breath: widest
  CHECK(near(float(ge::classic::q3_wet_lens(1.875)), -1));       // three quarters: narrowest
  CHECK(near(float(ge::classic::q3_wet_lens(2.5 + 0.625)), 1));  // and again a breath later
}

}  // namespace
