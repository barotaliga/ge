// Return to Castle Wolfenstein's guns when they fire (games/rtcw/defs/rtcw_shots.hpp): the damage
// and stray of each, how steady it is held, where a headshot counts and what it takes, armour, a
// scope's sway and a round's mark.
//
// ge:summary Test: Return to Castle Wolfenstein's gun damage, stray, shake, headshots, armour
// ge:keywords test rtcw shots damage spread headshot armor sway
// ge:skill shooter testing
#include <cmath>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"

namespace gc = ge::classic;
using C = gc::RtcwCastCharacter;

TEST(every_gun_has_its_round_and_nothing_else_does) {
  CHECK(gc::rtcw_sp_gun(gc::kRtcwWeaponMp40)->damage == 6);
  CHECK(gc::rtcw_sp_gun(gc::kRtcwWeaponMauser)->stray == 400);
  CHECK(gc::rtcw_sp_gun(gc::kRtcwWeaponSniperrifle)->scoped);
  CHECK(gc::rtcw_sp_gun(gc::kRtcwWeaponPanzerfaust) == nullptr);
  CHECK(gc::rtcw_sp_gun(gc::kRtcwWeaponNone) == nullptr);
  const gc::RtcwGun& venom = *gc::rtcw_sp_gun(gc::kRtcwWeaponVenom);
  CHECK(gc::rtcw_sp_round_damage(venom, false) == 12);
  CHECK(gc::rtcw_sp_round_damage(venom, true) == 6);
}

TEST(no_gun_is_held_perfectly_still) {
  CHECK(gc::rtcw_sp_shake(gc::kRtcwWeaponMauser, 0) == 0.15f);
  CHECK(gc::rtcw_sp_shake(gc::kRtcwWeaponLuger, 0) == 0.4f);
  CHECK(gc::rtcw_sp_shake(gc::kRtcwWeaponMp40, 255) == 1);
  CHECK(gc::rtcw_sp_cast_shake(1) == 0);
  CHECK(gc::rtcw_sp_cast_shake(0.5f) == 1);
}

TEST(headshots_kill_people_and_ring_off_the_rest) {
  struct Case {
    gc::RtcwHit hit;
    bool counts;
    int32_t takes;  // of a round that would take 10
  };
  const Case cases[] = {
      {{.target = C::kSoldier, .cause = gc::kRtcwDeathLuger}, true, 200},
      {{.target = C::kSoldier, .cause = gc::kRtcwDeathLuger, .through = true}, true, 20},
      {{.target = C::kSoldier, .cause = gc::kRtcwDeathVenom}, false, 200},
      {{.target = C::kBlackGuard, .cause = gc::kRtcwDeathMp40}, true, 20},
      {{.target = C::kBlackGuard, .cause = gc::kRtcwDeathMp40, .bare_head = true}, true, 200},
      {{.target = C::kProtosoldier, .cause = gc::kRtcwDeathMp40, .head_guarded = true}, true, 0},
      {{.target = C::kZombie, .cause = gc::kRtcwDeathMauser}, false, 20},
      {{.by_cast = true, .cause = gc::kRtcwDeathMp40, .skill = 2}, false, 20},
      {{.by_cast = true, .cause = gc::kRtcwDeathMp40, .skill = 3}, true, 20},
      {{.by_cast = true, .cause = gc::kRtcwDeathSniperrifle}, true, 20},
  };
  int n = 0;
  for (const Case& c : cases) {
    CHECK_MSG(gc::rtcw_sp_head_counts(c.hit) == c.counts, "case " + std::to_string(n));
    CHECK_MSG(gc::rtcw_sp_head_take(c.hit, 10) == c.takes, "case " + std::to_string(n));
    ++n;
  }
  // The heavy rifle drops a person wherever it hits, but not one behind another.
  CHECK(gc::rtcw_sp_body_take({.target = C::kEliteGuard, .cause = gc::kRtcwDeathGarand}, 25) ==
        200);
  CHECK(gc::rtcw_sp_body_take(
            {.target = C::kEliteGuard, .cause = gc::kRtcwDeathGarand, .through = true}, 12) == 12);
}

TEST(armour_keeps_two_thirds_while_it_lasts) {
  CHECK(gc::rtcw_armour_keeps(10, 100) == 7);
  CHECK(gc::rtcw_armour_keeps(10, 3) == 3);
  CHECK(gc::rtcw_armour_keeps(10, 0) == 0);
}

TEST(a_scope_sways_and_a_mark_is_set_back_towards_the_gun) {
  const auto still = gc::rtcw_sp_sway({0, 90, 0}, 0, 1500);
  const auto shaken = gc::rtcw_sp_sway({0, 90, 0}, 255, 1500);
  CHECK(std::fabs(shaken.y - 90) > 5 * std::fabs(still.y - 90));
  CHECK(std::fabs(shaken.y - 90) < 0.85f);
  const auto mark = gc::rtcw_shot_mark({10.5f, -3.5f, 7}, {0, -10, 0});
  CHECK(mark.x == 10 && mark.y == -4 && mark.z == 7);
}

TEST(a_shot_through_a_scope_climbs_then_sinks_and_drifts) {
  const gc::RtcwRecoil rifle = gc::rtcw_sp_recoil(gc::kRtcwWeaponSniperrifle);
  CHECK(rifle.up == 0.8f && rifle.aside == 0.5f);
  CHECK(gc::rtcw_sp_recoil(gc::kRtcwWeaponMauser).up == 0);
  const auto first = gc::rtcw_sp_recoil_step(rifle, 0, 0, 0);
  const auto last = gc::rtcw_sp_recoil_step(rifle, gc::kRtcwRecoilMs, 0, 0);
  CHECK(std::fabs(first.x + 0.2f) < 1e-6f && first.y > 0 && first.z == 0);
  CHECK(last.x > 0.1f && last.y < 0);
  CHECK(gc::rtcw_sp_recoil_step(rifle, 0, 1, 1).x < first.x);
}
