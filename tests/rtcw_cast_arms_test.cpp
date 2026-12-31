// Tests: the weapon a Return to Castle Wolfenstein character fights with
// (games/shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's character weapons: reach, choice, rounds
// ge:keywords rtcw cast weapon-choice weapon-range ammo refill monster-attack
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/server/rtcw_cast_arms.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;
using C = gc::RtcwCastCharacter;

struct Holder {
  gc::RtcwPlayerState ps;
  sv::RtcwArms arms;
  sv::RtcwArmsNow now;

  Holder(C character, std::initializer_list<int32_t> weapons) {
    now.now = 20000;
    now.character = character;
    for (const int32_t w : weapons) {
      ps.weapons[w / 32] |= 1 << (w % 32);
      ps.ammo[gc::rtcw_sp_ammo_slot(w)] = 100;
    }
  }
  int32_t chosen(float enemy_away, bool special = false) {
    now.enemy_away = enemy_away;
    sv::rtcw_cast_arms_choose(arms, ps, now, special);
    return arms.weapon;
  }
};

}  // namespace

TEST(reach_by_weapon_and_character) {
  const struct {
    C character;
    int32_t weapon;
    float range;
  } rows[] = {
      {C::kSoldier, gc::kRtcwWeaponMp40, 3000},
      {C::kSoldier, gc::kRtcwWeaponMauser, 8000},
      {C::kSoldier, gc::kRtcwWeaponFlamethrower, 575},
      {C::kSoldier, gc::kRtcwWeaponTesla, 670},
      {C::kSuperSoldier, gc::kRtcwWeaponTesla, 2000},
      {C::kLoper, gc::kRtcwWeaponMonsterAttack1, 60},
      {C::kZombie, gc::kRtcwWeaponMonsterAttack3, 44},
  };
  for (const auto& r : rows) {
    const Holder h(r.character, {r.weapon});
    CHECK_MSG(sv::rtcw_cast_arms_range(h.arms, h.ps, h.now, r.weapon) == r.range,
              std::to_string(r.weapon));
  }
}

TEST(chooses_what_reaches_first) {
  Holder h(C::kSoldier, {gc::kRtcwWeaponMp40, gc::kRtcwWeaponFlamethrower});
  CHECK(h.chosen(300) == gc::kRtcwWeaponFlamethrower);
  CHECK(h.chosen(900) == gc::kRtcwWeaponMp40);
  CHECK(h.chosen(5000) == gc::kRtcwWeaponFlamethrower);  // neither reaches: the one it wants most
  // while a weapon changes hands the choice stands
  h.ps.weapon_state = gc::kRtcwSpHandsRaising;
  CHECK(h.chosen(900) == gc::kRtcwWeaponFlamethrower);
  h.ps.weapon_state = gc::kRtcwSpHandsReady;
  // its script's choice stays while it has rounds
  h.arms.weapon = gc::kRtcwWeaponMp40;
  h.arms.by_script = true;
  CHECK(h.chosen(300) == gc::kRtcwWeaponMp40);
  h.ps.ammo[gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMp40)] = 0;
  CHECK(h.chosen(300) == gc::kRtcwWeaponFlamethrower && !h.arms.by_script);
}

TEST(grenades_and_own_moves_are_not_chosen) {
  Holder thrower(C::kSoldier, {gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwWeaponLuger});
  CHECK(thrower.chosen(400) == gc::kRtcwWeaponLuger);
  Holder bare(C::kSoldier, {});
  bare.ps.weapon = gc::kRtcwWeaponLuger;
  CHECK(bare.chosen(400) == 0 && bare.ps.weapon == 0);
}

TEST(special_attacks_rest) {
  Holder z(C::kZombie, {gc::kRtcwWeaponMonsterAttack1});
  const int32_t flame = gc::kRtcwWeaponMonsterAttack1;
  z.now.enemy_away = 300;
  CHECK(sv::rtcw_cast_arms_usable(z.arms, z.now, flame));
  z.arms.fired_at[static_cast<size_t>(flame)] = z.now.now - 4000;
  CHECK(!sv::rtcw_cast_arms_usable(z.arms, z.now, flame));
  z.arms.fired_at[static_cast<size_t>(flame)] = z.now.now - 4001;
  CHECK(sv::rtcw_cast_arms_usable(z.arms, z.now, flame));
  z.now.enemy_away = 1300;  // too far
  CHECK(!sv::rtcw_cast_arms_usable(z.arms, z.now, flame));
  z.now.enemy_away = -1;  // no enemy
  CHECK(!sv::rtcw_cast_arms_usable(z.arms, z.now, flame));
}

TEST(rounds_kept_up) {
  gc::RtcwPlayerState ps;
  const int32_t reserve = gc::rtcw_sp_ammo_slot(gc::kRtcwWeaponMp40);
  const int32_t clip = gc::rtcw_sp_clip_slot(gc::kRtcwWeaponMp40);
  ps.ammo[reserve] = 40;
  sv::rtcw_cast_arms_fill(ps, gc::kRtcwWeaponMp40);
  CHECK(ps.ammo_clip[clip] == 32 && ps.ammo[reserve] == 8);
  ps.ammo_clip[clip] = 0;
  ps.ammo[reserve] = sv::kRtcwEndlessAmmo;  // endless: not spent
  sv::rtcw_cast_arms_fill(ps, gc::kRtcwWeaponMp40);
  CHECK(ps.ammo_clip[clip] == 32 && ps.ammo[reserve] == sv::kRtcwEndlessAmmo);
  ps.ammo[reserve] = 801;
  sv::rtcw_cast_arms_stock(ps);
  CHECK(ps.ammo[reserve] == sv::kRtcwEndlessAmmo);
  ps.ammo[reserve] = 800;
  sv::rtcw_cast_arms_stock(ps);
  CHECK(ps.ammo[reserve] == 800);
}
