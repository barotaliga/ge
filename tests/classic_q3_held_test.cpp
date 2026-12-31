// Tests: Quake III Arena's first-person weapon as numbers
// (games/shooters_edge/games/q3/defs/q3_held.hpp): the hands' frame follows the torso's clips, the
// sway of a stride and the drift at rest, and the drop of a wide view.
//
// ge:summary Test: Quake III Arena's held weapon: the hands' frame, the sway, the drop
// ge:keywords test q3 held-weapon hands-frame sway drift fov-drop
// ge:skill classic shooter testing
#include <cmath>

#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_held.hpp"

namespace gc = ge::classic;

TEST(the_hands_follow_the_torso_lowering_and_firing_and_rest_otherwise) {
  gc::Q3AnimTable table;
  table.clips[size_t(gc::kQ3TorsoAttack)].first = 100;
  table.clips[size_t(gc::kQ3TorsoAttack2)].first = 120;
  table.clips[size_t(gc::kQ3TorsoDrop)].first = 140;
  table.clips[size_t(gc::kQ3TorsoStand)].first = 160;
  CHECK(gc::q3_hands_frame(table, 100) == 1 && gc::q3_hands_frame(table, 105) == 6);
  CHECK(gc::q3_hands_frame(table, 106) == 0);  // the attack clip's seventh frame is rest
  CHECK(gc::q3_hands_frame(table, 120) == 1 && gc::q3_hands_frame(table, 125) == 6);
  CHECK(gc::q3_hands_frame(table, 140) == 6 && gc::q3_hands_frame(table, 148) == 14);
  CHECK(gc::q3_hands_frame(table, 149) == 0);
  CHECK(gc::q3_hands_frame(table, 160) == 0 && gc::q3_hands_frame(table, 99) == 0);
}

TEST(a_stride_sways_the_weapon_each_way_in_turn_and_standing_it_only_drifts) {
  // Mid-step (the swing whole) at 320 units a second, the clock where the drift is nothing.
  const auto left = gc::q3_held_sway(320, 64, 0);
  const auto right = gc::q3_held_sway(320, 64 | 128, 0);
  CHECK(std::abs(left[0] - 1.6f) < 0.01f && std::abs(left[1] - 3.2f) < 0.01f);
  CHECK(std::abs(left[2] - 1.6f) < 0.01f);
  // The other foot: pitch the same way, yaw and roll the other.
  CHECK(left[0] == right[0] && left[1] == -right[1] && left[2] == -right[2]);
  // Between steps there is no stride in it.
  const auto between = gc::q3_held_sway(320, 0, 0);
  CHECK(between[0] == 0 && between[1] == 0 && between[2] == 0);
  // Standing: the drift alone, the same on all three, 0.4 degrees at its most.
  const auto still = gc::q3_held_sway(0, 0, 1571);  // a quarter turn of the clock's sine
  CHECK(std::abs(still[0] - 0.4f) < 0.001f && still[0] == still[1] && still[1] == still[2]);
  const auto back = gc::q3_held_sway(0, 0, 4712);
  CHECK(std::abs(back[0] + 0.4f) < 0.001f);
}

TEST(a_view_wider_than_ninety_degrees_lowers_the_weapon) {
  CHECK(gc::q3_held_drop(90) == 0 && gc::q3_held_drop(70) == 0);
  CHECK(std::abs(gc::q3_held_drop(110) + 4.0f) < 1e-5f);
}

TEST(a_hard_landing_sinks_the_view_for_150_ms_and_gives_it_back_over_300) {
  CHECK(gc::q3_fall_dip(gc::kQ3EvFallShort) == -8 && gc::q3_fall_dip(gc::kQ3EvFallFar) == -24);
  CHECK(gc::q3_fall_dip(gc::kQ3EvFallMedium) == -16 && gc::q3_fall_dip(gc::kQ3EvJump) == 0);
  CHECK(gc::q3_land_dip(-16, 0) == 0 && gc::q3_land_dip(-16, -20) == 0);
  CHECK(std::abs(gc::q3_land_dip(-16, 75) + 8) < 1e-5f);
  CHECK(std::abs(gc::q3_land_dip(-16, 150) + 16) < 1e-5f);
  CHECK(std::abs(gc::q3_land_dip(-16, 300) + 8) < 1e-5f);
  CHECK(gc::q3_land_dip(-16, 450) == 0 && gc::q3_land_dip(-16, 2000) == 0);
}

TEST(a_glide_gives_its_change_back_evenly_and_a_step_rises_four_units_an_event) {
  CHECK(gc::q3_glide_left(16, 0, 200) == 16 && gc::q3_glide_left(16, 50, 200) == 12);
  CHECK(gc::q3_glide_left(16, 200, 200) == 0 && gc::q3_glide_left(16, -5, 200) == 0);
  CHECK(gc::q3_step_rise(gc::kQ3EvStep4) == 4 && gc::q3_step_rise(gc::kQ3EvStep16) == 16);
  CHECK(gc::q3_step_rise(gc::kQ3EvFallShort) == 0);
}

TEST(a_single_shot_flashes_for_a_fiftieth_of_a_second_and_a_steady_weapon_while_it_fires) {
  CHECK(gc::q3_flash_shown(gc::kQ3Machinegun, false, 0));
  CHECK(gc::q3_flash_shown(gc::kQ3RocketLauncher, false, 20));
  CHECK(!gc::q3_flash_shown(gc::kQ3RocketLauncher, false, 21));
  CHECK(!gc::q3_flash_shown(gc::kQ3Machinegun, true, -1));
  CHECK(gc::q3_flash_shown(gc::kQ3LightningGun, true, -1));
  CHECK(!gc::q3_flash_shown(gc::kQ3LightningGun, false, 0));
  CHECK(gc::q3_flash_shown(gc::kQ3Gauntlet, true, 500));
}
