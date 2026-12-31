// Return to Castle Wolfenstein's multiplayer classes: what each carries, and what a side's medics
// give the rest.
//
// ge:summary Return to Castle Wolfenstein's class outfits: guns, rounds, tools, starting health
// ge:keywords rtcw rtcw-classes loadout outfit medic engineer lieutenant soldier test
// ge:skill classic shooter
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"

#include <cstdint>
#include <initializer_list>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"

namespace {

namespace gc = ge::classic;

gc::RtcwPlayerState dressed(gc::RtcwMpOutfit want) {
  gc::RtcwPlayerState ps{};
  gc::rtcw_mp_outfit(ps, want);
  return ps;
}

bool has(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return (uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32) & 1U) != 0;
}

int32_t loaded(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ps.ammo_clip[gc::rtcw_mp_weapon(weapon).clip_of];
}

int32_t spare(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ps.ammo[gc::rtcw_mp_weapon(weapon).ammo_of];
}

}  // namespace

TEST(each_side_has_its_own_pistol_grenade_and_gun) {
  const gc::RtcwPlayerState axis = dressed({.play_as = gc::kRtcwMpEngineer, .axis = true});
  const gc::RtcwPlayerState allies = dressed({.play_as = gc::kRtcwMpEngineer, .axis = false});
  for (const int32_t w :
       {gc::kRtcwMpWeaponLuger, gc::kRtcwMpWeaponGrenadeLauncher, gc::kRtcwMpWeaponMp40}) {
    CHECK(has(axis, w));
    CHECK(!has(allies, w));
  }
  for (const int32_t w :
       {gc::kRtcwMpWeaponColt, gc::kRtcwMpWeaponGrenadePineapple, gc::kRtcwMpWeaponThompson}) {
    CHECK(!has(axis, w));
    CHECK(has(allies, w));
  }
  CHECK(axis.weapon == gc::kRtcwMpWeaponMp40);
  CHECK(allies.weapon == gc::kRtcwMpWeaponThompson);
  CHECK(loaded(axis, gc::kRtcwMpWeaponLuger) == 8);
  CHECK(spare(axis, gc::kRtcwMpWeaponLuger) == 24);
}

TEST(each_class_brings_its_tools_and_nobody_elses) {
  const gc::RtcwPlayerState medic = dressed({.play_as = gc::kRtcwMpMedic});
  const gc::RtcwPlayerState engineer = dressed({.play_as = gc::kRtcwMpEngineer});
  const gc::RtcwPlayerState officer = dressed({.play_as = gc::kRtcwMpLieutenant});
  const gc::RtcwPlayerState soldier = dressed({.play_as = gc::kRtcwMpSoldier});
  CHECK(loaded(medic, gc::kRtcwMpWeaponMedicSyringe) == 10);
  CHECK(has(medic, gc::kRtcwMpWeaponMedkit) && !has(soldier, gc::kRtcwMpWeaponMedkit));
  CHECK(has(engineer, gc::kRtcwMpWeaponDynamite) && has(engineer, gc::kRtcwMpWeaponPliers));
  CHECK(has(officer, gc::kRtcwMpWeaponSmokeGrenade) && has(officer, gc::kRtcwMpWeaponAmmo));
  CHECK(!has(soldier, gc::kRtcwMpWeaponSmokeGrenade) && !has(soldier, gc::kRtcwMpWeaponDynamite));
  // Grenades, and the rounds beside the first magazine, by class.
  const gc::RtcwPlayerState* const all[] = {&soldier, &medic, &engineer, &officer};
  const int32_t grenades[] = {4, 1, 8, 1}, rounds[] = {64, 0, 32, 32};
  for (int i = 0; i < 4; ++i) {
    CHECK(loaded(*all[i], gc::kRtcwMpWeaponGrenadeLauncher) == grenades[i]);
    CHECK(loaded(*all[i], gc::kRtcwMpWeaponMp40) == 32);
    CHECK(spare(*all[i], gc::kRtcwMpWeaponMp40) == rounds[i]);
    CHECK(all[i]->stats[gc::kRtcwStatPlayerClass] == i);
  }
}

TEST(only_a_soldier_may_ask_for_a_heavy_gun) {
  gc::RtcwPlayerState ps{};
  gc::RtcwMpOutfit want{.play_as = gc::kRtcwMpSoldier, .gun = gc::kRtcwMpGunVenom};
  gc::rtcw_mp_outfit(ps, want);
  CHECK(ps.weapon == gc::kRtcwMpWeaponVenom);
  CHECK(loaded(ps, gc::kRtcwMpWeaponVenom) == 500);
  want = {.play_as = gc::kRtcwMpSoldier, .gun = gc::kRtcwMpGunMauser};
  gc::rtcw_mp_outfit(ps, want);
  CHECK(has(ps, gc::kRtcwMpWeaponMauser) && has(ps, gc::kRtcwMpWeaponSniperrifle));
  CHECK(!has(ps, gc::kRtcwMpWeaponVenom));  // the last life's gun is gone
  // A lieutenant who asks is given the side's own, and the request forgotten.
  want = {.play_as = gc::kRtcwMpLieutenant, .gun = gc::kRtcwMpGunVenom, .axis = false};
  gc::rtcw_mp_outfit(ps, want);
  CHECK(ps.weapon == gc::kRtcwMpWeaponThompson);
  CHECK(want.gun == gc::kRtcwMpGunThompson);
  want = {.play_as = gc::kRtcwMpLieutenant, .gun = gc::kRtcwMpGunSten, .axis = true};
  gc::rtcw_mp_outfit(ps, want);
  CHECK(ps.weapon == gc::kRtcwMpWeaponSten);
}

TEST(a_knife_fight_leaves_the_guns_at_home) {
  const gc::RtcwPlayerState medic = dressed({.play_as = gc::kRtcwMpMedic, .knives_only = true});
  CHECK(medic.weapon == gc::kRtcwMpWeaponKnife);
  CHECK(!has(medic, gc::kRtcwMpWeaponLuger) && !has(medic, gc::kRtcwMpWeaponMp40));
  CHECK(loaded(medic, gc::kRtcwMpWeaponMedicSyringe) == 20);
  const gc::RtcwPlayerState officer =
      dressed({.play_as = gc::kRtcwMpLieutenant, .knives_only = true});
  CHECK(!has(officer, gc::kRtcwMpWeaponSmokeGrenade));
}

TEST(medics_raise_the_health_a_side_starts_with) {
  CHECK(gc::rtcw_mp_health(0) == 100);
  CHECK(gc::rtcw_mp_health(2) == 120);
  CHECK(gc::rtcw_mp_health(3) == 125);
}
