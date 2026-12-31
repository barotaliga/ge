// Return to Castle Wolfenstein's multiplayer guns in numbers (games/rtcw/defs/rtcw_mp_shots.hpp).
//
// ge:summary Test: Return to Castle Wolfenstein's multiplayer damage, stray, headshots, the knife
// ge:keywords test rtcw multiplayer damage spread headshot backstab scope recoil
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"

#include <cmath>

#include "check.hpp"

namespace {

namespace gc = ge::classic;

const gc::RtcwGun& gun(int32_t weapon) {
  static constexpr gc::RtcwGun kNone{};
  const gc::RtcwGun* found = gc::rtcw_mp_gun(weapon);
  CHECK(found != nullptr);
  return found ? *found : kNone;
}

}  // namespace

TEST(only_what_fires_rounds_or_cuts_has_a_row) {
  CHECK(gun(gc::kRtcwMpWeaponMauser).damage > 5 * gun(gc::kRtcwMpWeaponMp40).damage);
  CHECK(gun(gc::kRtcwMpWeaponSniperrifle).scoped);
  CHECK(!gun(gc::kRtcwMpWeaponMauser).scoped);
  CHECK(gc::rtcw_mp_gun(gc::kRtcwMpWeaponPanzerfaust) == nullptr);
  CHECK(gc::rtcw_mp_gun(0) == nullptr);
}

TEST(a_steady_hand_strays_least_and_a_jump_most) {
  const gc::RtcwGun& sten = gun(gc::kRtcwMpWeaponSten);
  CHECK(std::fabs(gc::rtcw_mp_shake(sten, 0, false) - 0.15f) < 1e-6f);
  CHECK(gc::rtcw_mp_shake(sten, 255, false) == 1);
  CHECK(gc::rtcw_mp_shake(sten, 0, true) == 2);
  // The rifle without its scope never steadies.
  CHECK(gc::rtcw_mp_shake(gun(gc::kRtcwMpWeaponMauser), 0, false) == 1);
}

TEST(a_head_doubles_a_round_and_takes_fifty_at_least) {
  CHECK(gc::rtcw_mp_head_take(14) == 50);
  CHECK(gc::rtcw_mp_head_take(80) == 160);
  CHECK(gc::rtcw_mp_finds_heads(gc::rtcw_mp_weapon(gc::kRtcwMpWeaponMp40).death));
  CHECK(!gc::rtcw_mp_finds_heads(gc::kRtcwMpDeathVenom));
  CHECK(!gc::rtcw_mp_finds_heads(gc::kRtcwMpDeathKnife));
}

TEST(a_blade_from_behind_kills) {
  CHECK(gc::rtcw_mp_knife_damage(false, 4) == 14);
  CHECK(gc::rtcw_mp_knife_damage(true, 0) == 100);
}

TEST(the_head_leans_with_the_view_but_less) {
  const ge::shooter::Vec3f level = gc::rtcw_mp_head_at({0, 0, 0}, 40);
  CHECK(std::fabs(level.x - 5) < 1e-4f && std::fabs(level.z - 38) < 1e-4f);
  const ge::shooter::Vec3f down = gc::rtcw_mp_head_at({60, 0, 0}, 40);
  CHECK(down.x > level.x && down.z < level.z);
  // Up is written as a turn past three quarters.
  CHECK(gc::rtcw_mp_head_at({300, 0, 0}, 40).x < 0);
}

TEST(a_shot_through_the_scope_throws_the_view_up_first) {
  CHECK(gc::rtcw_mp_recoil_step(0.5f, 0, 0, 0).x == -2);
  CHECK(gc::rtcw_mp_recoil_step(0.5f, 299, 0, 0).x > 0);
}
