// Quake's, Quake II's and Quake III Arena's weapons in Return to Castle Wolfenstein's hands: whose
// numbers each fires by, and the trigger's clock and rounds in both releases.
//
// ge:summary Tests: another game's weapons worn in this game's hands, numbers and trigger
// ge:keywords rtcw classic-remix sv_wear worn-arms worn-hands refire rounds test
// ge:skill classic shooter
#include <cmath>
#include <iterator>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_arms.hpp"

namespace gc = ge::classic;

namespace {

constexpr auto kSingle = gc::RtcwRelease::kSingle;
constexpr auto kMulti = gc::RtcwRelease::kMulti;

// Steps of 50 ms with the button down for `ms`, `weapon` in the hands: how many shots leave it.
struct Hands {
  gc::RtcwPlayerState ps;
  gc::RtcwMoveKeep keep;
  gc::RtcwMove m;
  gc::RtcwMoveRules rules;

  Hands(std::string_view wear, gc::RtcwRelease release, int32_t weapon) {
    rules = gc::rtcw_move_rules(release);
    ps.weapon = weapon;
    ps.stats[gc::kRtcwStatHealth] = 100;
    m.worn = gc::rtcw_worn(wear, release);
    m.cmd.weapon = uint8_t(weapon);
    m.cmd.buttons = gc::kRtcwButtonAttack;
  }
  int shots(int32_t ms, int32_t water = 0) {
    const int32_t fire = rules.release == kMulti ? gc::kRtcwMpEventFire : gc::kRtcwSpEventFire;
    int count = 0;
    for (int32_t t = 0; t < ms; t += 50) {
      const int32_t before = ps.event_sequence;
      m.cmd.server_time += 50;
      gc::rtcw_hands_step(ps, keep, m, rules, gc::RtcwBodyAnim{}, 50, water);
      for (int32_t n = before; n < ps.event_sequence; ++n)
        count += (ps.events[size_t(n % gc::kRtcwMaxEvents)] & 0xff) == fire ? 1 : 0;
    }
    return count;
  }
};

}  // namespace

TEST(only_the_games_the_setting_names_are_worn) {
  CHECK(gc::rtcw_worn("", kSingle) == nullptr);
  CHECK(gc::rtcw_worn("q9", kMulti) == nullptr);
  CHECK(gc::rtcw_worn_arm(nullptr, gc::kRtcwWeaponMp40) == nullptr);
  for (const std::string_view id : {"q1", "q2", "q3"})
    for (const auto release : {kSingle, kMulti}) {
      const gc::RtcwWorn* worn = gc::rtcw_worn(id, release);
      if (worn == nullptr) continue;  // that game is not built in
      CHECK(gc::rtcw_worn_id(*worn) == id);
      const int32_t dynamite =
          release == kSingle ? int32_t{gc::kRtcwWeaponDynamite} : gc::kRtcwMpWeaponDynamite;
      const int32_t rocket =
          release == kSingle ? int32_t{gc::kRtcwWeaponPanzerfaust} : gc::kRtcwMpWeaponPanzerfaust;
      CHECK(gc::rtcw_worn_arm(worn, dynamite) == nullptr);
      CHECK(gc::rtcw_worn_arm(worn, 0) == nullptr && gc::rtcw_worn_arm(worn, 999) == nullptr);
      const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(worn, rocket);
      CHECK(arm != nullptr && arm->name == "rocket launcher" && arm->charge.weapon == rocket);
      // A save finds the charge again by its number.
      const int32_t number = gc::rtcw_worn_charge_number(&arm->charge);
      CHECK(number >= gc::kRtcwWornCharges && gc::rtcw_worn_charge(number) == &arm->charge);
    }
  CHECK(gc::rtcw_worn_charge_number(gc::rtcw_sp_charge(gc::kRtcwWeaponPanzerfaust)) == 0);
  CHECK(gc::rtcw_worn_charge(5) == nullptr && gc::rtcw_worn_charge(99999) == nullptr);
}

#if SE_BUILT_Q1
TEST(quakes_numbers_are_worn) {
  const gc::RtcwWorn* q1 = gc::rtcw_worn("q1", kMulti);
  const gc::RtcwWornArm& super = *gc::rtcw_worn_arm(q1, gc::kRtcwMpWeaponMp40);
  CHECK(super.lines == 14 && super.damage == 4 && super.cost == 2 && super.gap_ms == 700);
  // The axe to the lightning gun, at the arsenal's own pace and cost.
  constexpr int32_t kInOrder[] = {gc::kRtcwMpWeaponKnife,       gc::kRtcwMpWeaponLuger,
                                  gc::kRtcwMpWeaponMp40,        gc::kRtcwMpWeaponFg42,
                                  gc::kRtcwMpWeaponVenom,       gc::kRtcwMpWeaponGrenadeLauncher,
                                  gc::kRtcwMpWeaponPanzerfaust, gc::kRtcwMpWeaponTesla};
  for (size_t i = 0; i < std::size(kInOrder); ++i) {
    const auto& row = shooters_edge::profiles::kQ1Weapons[i];
    const gc::RtcwWornArm& arm = *gc::rtcw_worn_arm(q1, kInOrder[i]);
    CHECK_MSG(arm.cost == row.cost && arm.gap_ms == std::lround(row.refire * 1000),
              std::string(arm.name));
  }
  const gc::RtcwWornArm& nails = *gc::rtcw_worn_arm(q1, gc::kRtcwMpWeaponMauser);
  CHECK(nails.charge.inert && nails.strike == 9 && nails.charge.speed == 1000);
  const gc::RtcwWornArm& rocket = *gc::rtcw_worn_arm(q1, gc::kRtcwMpWeaponPanzerfaust);
  CHECK(rocket.strike == 100 && rocket.charge.blast == 120 && rocket.charge.reach == 160);
}

TEST(a_worn_gun_fires_by_its_own_clock_and_never_reloads) {
  // The super shotgun, two rounds a shot: the clip's first, then what is carried.
  for (const auto release : {kSingle, kMulti}) {
    const int32_t weapon =
        release == kSingle ? int32_t{gc::kRtcwWeaponMp40} : gc::kRtcwMpWeaponMp40;
    Hands h("q1", release, weapon);
    const bool single = release == kSingle;
    const int32_t clip =
        single ? gc::rtcw_sp_clip_slot(weapon) : gc::rtcw_mp_weapon(weapon).clip_of;
    const int32_t more =
        single ? gc::rtcw_sp_ammo_slot(weapon) : gc::rtcw_mp_weapon(weapon).ammo_of;
    h.ps.ammo_clip[clip] = 3;
    h.ps.ammo[more] = 4;
    CHECK(gc::rtcw_left_to_fire(h.ps, h.m, h.rules) == 7);
    CHECK(h.shots(700) == 1);
    CHECK(h.ps.ammo_clip[clip] == 1 && h.ps.ammo[more] == 4);
    CHECK(h.shots(1400, 3) == 2);  // in the water too
    CHECK(h.ps.ammo_clip[clip] == 0 && h.ps.ammo[more] == 1);
    CHECK(h.shots(1400) == 0);  // one round is not enough
    CHECK(h.ps.ammo[more] == 1);
    h.m.cmd.buttons = 0;
    h.shots(600);
    CHECK(h.ps.weapon_state == 0 && h.ps.weapon_time == 0);
  }
}

TEST(a_worn_knife_takes_no_rounds_and_a_worn_grenade_is_never_held_lit) {
  Hands axe("q1", kSingle, gc::kRtcwWeaponKnife);
  CHECK(axe.shots(1000) == 2);
  Hands lob("q1", kSingle, gc::kRtcwWeaponGrenadeLauncher);
  lob.ps.ammo_clip[gc::rtcw_sp_clip_slot(gc::kRtcwWeaponGrenadeLauncher)] = 5;
  CHECK(lob.shots(600) == 1);
  CHECK(lob.ps.grenade_time_left == 0);
}
#endif

#if SE_BUILT_Q2
TEST(a_press_too_early_waits_for_quake_twos_weapon) {
  for (const auto release : {kSingle, kMulti}) {
    const bool single = release == kSingle;
    const int32_t weapon = single ? int32_t{gc::kRtcwWeaponMauser} : gc::kRtcwMpWeaponMauser;
    Hands h("q2", release, weapon);
    h.ps.ammo_clip[single ? gc::rtcw_sp_clip_slot(weapon) : gc::rtcw_mp_weapon(weapon).clip_of] =
        10;
    CHECK(h.shots(50) == 1);
    h.m.cmd.buttons = 0;
    CHECK(h.shots(100) == 0);
    h.m.cmd.buttons = gc::kRtcwButtonAttack;
    CHECK(h.shots(100) == 0);  // too early
    h.m.cmd.buttons = 0;
    CHECK(h.shots(3000) == 1);  // and there it goes, once
  }
}

TEST(quake_twos_numbers_differ_between_the_campaign_and_a_match) {
  const gc::RtcwWorn* alone = gc::rtcw_worn("q2", kSingle);
  const gc::RtcwWorn* match = gc::rtcw_worn("q2", kMulti);
  const gc::RtcwWornArm& rail = *gc::rtcw_worn_arm(alone, gc::kRtcwWeaponMauser);
  const gc::RtcwWornArm& shared = *gc::rtcw_worn_arm(match, gc::kRtcwMpWeaponMauser);
  CHECK(rail.pierces && rail.damage == 150 && shared.damage == 100);
  const gc::RtcwWornArm& chain = *gc::rtcw_worn_arm(match, gc::kRtcwMpWeaponVenom);
  CHECK(chain.lines == 3 && chain.cost == 3 && chain.gap_ms == 100);
  Hands h("q2", kMulti, gc::kRtcwMpWeaponVenom);
  h.ps.ammo[gc::rtcw_mp_weapon(gc::kRtcwMpWeaponVenom).ammo_of] = 100;
  CHECK(h.shots(1000) == 10);
}
#endif

#if SE_BUILT_Q3
TEST(quake_threes_numbers_are_worn) {
  const gc::RtcwWorn* q3 = gc::rtcw_worn("q3", kSingle);
  const gc::RtcwWornArm& arc = *gc::rtcw_worn_arm(q3, gc::kRtcwWeaponFlamethrower);
  CHECK(arc.reach == 768 && arc.damage == 8 && arc.gap_ms == 50 && !arc.pierces);
  const gc::RtcwWornArm& great = *gc::rtcw_worn_arm(q3, gc::kRtcwWeaponTesla);
  CHECK(great.strike == 100 && great.charge.blast == 100 && great.charge.reach == 120);
  const gc::RtcwWornArm& gun = *gc::rtcw_worn_arm(q3, gc::kRtcwWeaponMp40);
  CHECK(gun.round && gun.damage == 7);
  CHECK(gc::rtcw_worn_arm(gc::rtcw_worn("q3", kMulti), gc::kRtcwMpWeaponMp40)->damage == 5);
  const gc::RtcwWornArm& plasma = *gc::rtcw_worn_arm(q3, gc::kRtcwWeaponVenom);
  CHECK(!plasma.charge.inert && plasma.strike == 20 && plasma.charge.speed == 2000);
}
#endif
