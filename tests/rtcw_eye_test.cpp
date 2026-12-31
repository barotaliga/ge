// The player's eye in Return to Castle Wolfenstein (games/rtcw/client/rtcw_eye.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's first-person view: kick, blow, landing, shake
// ge:keywords rtcw rtcw_eye view-kick recoil damage-kick landing-dip step-smoothing camera-shake
// ge:skill camera classic testing
#include "shooters_edge/games/rtcw/client/rtcw_eye.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

// A player who stands still, whole, and the view asked of him.
struct Standing {
  gc::RtcwPlayerState ps;
  cl::RtcwEye eye;
  ge::core::Rng rng{7};
  gc::StrideFeel feel;

  bool jolted = false;

  Standing() {
    ps.stats[gc::kRtcwStatHealth] = 100;
    ps.view_height = 40;
    at(0);
  }
  cl::RtcwEyeView at(int32_t ms, int32_t frame_ms = 10) {
    cl::RtcwEyeNow now{.ps = &ps, .now_ms = ms, .frame_ms = frame_ms};
    now.jolted = jolted;
    return cl::rtcw_eye_view(eye, feel, now, rng);
  }
};

bool near(float a, float b, float by = 0.01f) { return std::fabs(a - b) <= by; }

constexpr float kHere[3] = {0, 0, 0};

}  // namespace

TEST(a_player_who_stands_still_sees_from_his_eyes) {
  Standing s;
  s.ps.view_angles[1] = 90;
  const cl::RtcwEyeView v = s.at(1000);
  CHECK(near(v.origin[2], 40) && near(v.angles[0], 0) && near(v.angles[1], 90));
  CHECK(near(v.axes[0][1], 1));
  CHECK(near(v.weapon.eye[2], 40));
}

TEST(a_shot_kicks_the_view_up_and_it_comes_back) {
  Standing s;
  cl::rtcw_eye_shot(s.eye, gc::kRtcwWeaponMauser, kHere, s.rng, 1000);
  float highest = 0;
  int32_t settled = 0;
  for (int32_t ms = 1010; ms < 4000; ms += 10) {
    const float pitch = s.at(ms).angles[0];
    CHECK(pitch <= 0);
    highest = std::min(highest, pitch);
    if (pitch != 0) settled = ms;
  }
  CHECK(highest < -0.5f && highest > -2);
  CHECK(settled > 1050 && settled < 2000);
}

TEST(the_kick_is_the_same_at_any_frame_rate_the_spring_can_follow) {
  Standing slow, fast;
  slow.eye.kick_speed[0] = fast.eye.kick_speed[0] = -60;
  float a = 0, b = 0;
  for (int32_t ms = 60; ms <= 240; ms += 60) a = slow.at(ms, 60).angles[0];
  for (int32_t ms = 20; ms <= 240; ms += 20) b = fast.at(ms, 20).angles[0];
  CHECK_BITS(a, b);
}

TEST(a_blast_kicks_harder_the_nearer_and_never_past_ten_degrees) {
  Standing s;
  cl::rtcw_eye_blast(s.eye, 1100, s.rng);
  CHECK(s.eye.kick_speed[0] == 0);
  cl::rtcw_eye_blast(s.eye, 512, s.rng);
  CHECK(near(s.eye.kick_speed[0], -120));
  cl::rtcw_eye_blast(s.eye, 1, s.rng);
  CHECK(near(s.at(1000).angles[0], -10));
}

TEST(a_rumble_jumps_the_view_within_its_numbers) {
  Standing s;
  bool up = false, down = false;
  for (int k = 0; k < 100; ++k) {
    cl::rtcw_eye_rattle(s.eye, 5, 5, s.rng);
    up = up || s.eye.kick_speed[0] < 0;
    down = down || s.eye.kick_speed[0] > 0;
    CHECK(std::fabs(s.eye.kick_speed[0]) <= 37.5f && std::fabs(s.eye.kick_speed[1]) <= 75);
    CHECK(s.eye.kick_speed[2] == -s.eye.kick_speed[1]);
  }
  CHECK(up && down);
}

TEST(a_blow_from_the_front_tips_the_view_back_and_leaves_blood) {
  Standing s;
  s.ps.damage_event = 1;
  s.ps.damage_count = 20;
  // The blow flies along -x, so it comes from ahead.
  s.ps.damage_yaw = 127;
  s.ps.damage_pitch = 0;
  s.at(1000);
  CHECK(near(s.at(1100).angles[0], -8, 0.2f));
  CHECK(near(s.at(1300).angles[0], -4, 0.2f));
  const cl::RtcwEyeView v = s.at(1200);
  const auto blood = cl::rtcw_eye_blood(s.eye, v, 1200);
  CHECK(blood.size() == 1);
  CHECK(!blood.empty() && near(blood[0].at[0], 8, 1) && blood[0].picture == 2);
  CHECK(cl::rtcw_eye_blood(s.eye, v, 1500).empty());
  CHECK(near(s.at(1600).angles[0], 0));
}

TEST(a_blow_from_the_side_rolls_the_view_and_a_fall_only_tips_it) {
  Standing s;
  s.ps.damage_event = 1;
  s.ps.damage_count = 50;
  s.ps.damage_yaw = 191;  // it flies along -y: from the left
  s.at(1000);
  const cl::RtcwEyeView v = s.at(1100);
  CHECK(near(v.angles[2], 10, 0.2f) && near(v.angles[0], 0, 0.3f));

  Standing fell;
  fell.ps.damage_event = 1;
  fell.ps.damage_count = 1;
  fell.ps.damage_yaw = fell.ps.damage_pitch = 255;
  fell.at(1000);
  const cl::RtcwEyeView down = fell.at(1100);
  CHECK(near(down.angles[0], -5) && near(down.angles[2], 0));
  CHECK(cl::rtcw_eye_blood(fell.eye, down, 1100).empty());
}

TEST(crouching_steps_and_landings_move_the_eye_smoothly) {
  Standing s;
  s.at(1000);
  s.ps.view_height = 20;
  CHECK(near(s.at(1010).origin[2], 40));
  CHECK(near(s.at(1060).origin[2], 30));
  CHECK(near(s.at(1110).origin[2], 20));

  cl::rtcw_eye_step(s.eye, 16, 2000);
  CHECK(near(s.at(2000).origin[2], 4));
  cl::rtcw_eye_step(s.eye, 16, 2100);  // half the first is left
  CHECK(near(s.at(2100).origin[2], -4));
  CHECK(near(s.at(2300).origin[2], 20));

  cl::rtcw_eye_land(s.eye, cl::RtcwFall::kSoft, kHere, 3000);
  CHECK(near(s.at(3075).origin[2], 16));
  CHECK(near(s.at(3150).origin[2], 12));
  CHECK(near(s.at(3300).origin[2], 16));
  CHECK(near(s.at(3450).origin[2], 20));
}

TEST(with_the_jolt_on_a_blow_and_a_landing_are_left_to_it_but_the_blood_stays) {
  Standing s;
  s.jolted = true;
  s.ps.damage_event = 1;
  s.ps.damage_count = 20;
  s.ps.damage_yaw = 127;
  s.at(1000);
  const cl::RtcwEyeView v = s.at(1200);
  CHECK(near(v.angles[0], 0) && near(v.angles[2], 0));
  CHECK(cl::rtcw_eye_blood(s.eye, v, 1200).size() == 1);
  float way[3];
  CHECK(cl::rtcw_blow_way(s.ps, way));
  CHECK(near(way[0], -1) && near(way[1], 0, 0.02f) && near(way[2], 0));
  s.ps.damage_yaw = s.ps.damage_pitch = 255;
  CHECK(!cl::rtcw_blow_way(s.ps, way));

  cl::rtcw_eye_land(s.eye, cl::RtcwFall::kHurt50, kHere, 3000, false);
  const cl::RtcwEyeView down = s.at(3150);
  CHECK(near(down.origin[2], 40) && near(down.angles[0], 0));
  CHECK(near(down.weapon.landing, -24));  // the held weapon still dips
}

TEST(a_lean_puts_the_eye_to_the_side_and_half_as_much_over) {
  Standing s;
  s.ps.lean = 28;
  const cl::RtcwEyeView v = s.at(1000);
  CHECK(near(v.angles[2], 14));
  CHECK(v.origin[1] < -27 && v.origin[1] >= -28);
}

TEST(a_shake_is_felt_near_by_fades_and_ends) {
  Standing s;
  cl::rtcw_eye_shake(s.eye, 1, 1000, kHere, 400, 1000);
  float early = 0, late = 0;
  for (int32_t ms = 1000; ms < 1300; ms += 10)
    early = std::max(early, std::fabs(s.at(ms).angles[0]));
  for (int32_t ms = 1700; ms < 2000; ms += 10) late = std::max(late, std::fabs(s.at(ms).angles[0]));
  CHECK(early > 8 && late < 2 && late > 0);
  CHECK(s.at(2000).angles[0] == 0);
  s.ps.origin[0] = 500;
  cl::rtcw_eye_shake(s.eye, 1, 1000, kHere, 400, 3000);
  CHECK(s.at(3050).angles[0] == 0);
}

TEST(a_harder_shake_told_by_a_match_lasts_longer) {
  Standing s;
  cl::rtcw_eye_rock(s.eye, .5f, s.rng, 1000);
  float early = 0, late = 0;
  for (int32_t ms = 1000; ms < 1100; ms += 5)
    early = std::max(early, std::fabs(s.at(ms).angles[1]));
  for (int32_t ms = 1200; ms < 1250; ms += 5) late = std::max(late, std::fabs(s.at(ms).angles[1]));
  CHECK(early > 4 && early <= 8 && late > 0 && late < 2);
  CHECK(s.at(1250).angles[1] == 0);
  cl::rtcw_eye_rock(s.eye, 1, s.rng, 2000);
  CHECK(s.at(2900).angles[1] != 0);
  CHECK(s.at(3000).angles[1] == 0);
}

TEST(no_more_than_four_shakes_run_at_once) {
  Standing s;
  for (int k = 0; k < 4; ++k) cl::rtcw_eye_shake(s.eye, .01f, 500, kHere, 200, 1000);
  cl::rtcw_eye_shake(s.eye, 1, 500, kHere, 200, 1100);
  for (const cl::RtcwShake& k : s.eye.shakes) CHECK(k.strength < .02f);
}

TEST(the_dead_lie_on_their_side_and_look_at_who_did_it) {
  Standing s;
  s.ps.stats[gc::kRtcwStatHealth] = 0;
  s.ps.stats[gc::kRtcwStatDeadYaw] = 135;
  s.ps.view_height = -16;
  s.ps.lean = 20;
  const cl::RtcwEyeView v = s.at(1000);
  CHECK(near(v.angles[0], -15) && near(v.angles[1], 135) && near(v.angles[2], 40));
  CHECK(near(v.origin[2], -16) && near(v.origin[1], 0));
}

TEST(a_mounted_gun_turns_the_view_and_keeps_the_eye_behind_it) {
  Standing s;
  const float gun[3] = {100, 50, 10}, way[3] = {0, 90, 0};
  s.ps.view_locked = 1;
  const cl::RtcwEyeNow now{.ps = &s.ps, .now_ms = 1000, .holder_at = gun, .holder_angles = way};
  const cl::RtcwEyeView v = cl::rtcw_eye_view(s.eye, s.feel, now, s.rng);
  CHECK(near(v.angles[1], 90));
  CHECK(near(v.origin[0], 100) && near(v.origin[1], 16) && near(v.origin[2], 40));
}
