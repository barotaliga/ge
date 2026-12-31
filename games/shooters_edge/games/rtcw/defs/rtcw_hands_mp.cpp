// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (each weapon's handling: how a turn spreads its aim and how far a shot kicks it, numbers the
// game fixes)
//
// Return to Castle Wolfenstein's weapon in the hands, multiplayer's weapons and rules
// (rtcw_hands.hpp). The phases are single player's (rtcw_hands_sp.cpp); what differs is listed in
// the header: the mounted gun fires here, a grenade held too long is thrown, the player's own
// setting decides whether the machine guns and pistols reload by themselves, the class weapons
// wait on their charges, a zoomed trigger fires the binoculars' marker (the server's step), and
// every weapon reads multiplayer's own row (rtcw_mp_weapons.hpp).
//
// ge:summary Return to Castle Wolfenstein's multiplayer weapon step and aim spread
// ge:keywords rtcw hands weapon-step multiplayer reload auto-reload fire heat grenade-fuse
// ge:keywords mounted-gun class-charge akimbo aim-spread
// ge:skill shooter classic
// ge:test tests/rtcw_hands_test.cpp
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"

namespace ge::classic {

namespace {

// Entity flags the hands read.
constexpr int32_t kEfCrouching = 32, kEfMelee = 2048, kEfZooming = 0x400000;
// The player's kept values: the team (3 a spectator) and the mounted gun held.
constexpr int kPersTeam = 3, kTeamSpectator = 3, kPersMountedGun = 12;
constexpr int kPowerHaste = 3;
// The characters whose weapons the hands treat apart.
constexpr int32_t kAiLoper = 8, kAiSeaLoper = 9, kAiProtoSoldier = 16;
constexpr int32_t kClassLieutenant = 3;
constexpr int32_t kMoveDead = 3;
constexpr int32_t kGameWolf = 5;
constexpr int32_t kWeaponCount = kRtcwMpWeaponCount;
constexpr int32_t kMountedGunGap = 100;
constexpr int32_t kLockJitter = 2;  // the view shakes while the mounted gun fires

int32_t to_whole(float f) {
  if (!(f > -2147483648.0f && f < 2147483648.0f)) return std::numeric_limits<int32_t>::min();
  return static_cast<int32_t>(f);
}

bool holds(const RtcwPlayerState& ps, int32_t w) {
  return ((ps.weapons[w >> 5] >> (w & 31)) & 1) != 0;
}

bool one_of(int32_t w, std::initializer_list<int32_t> set) {
  for (const int32_t s : set)
    if (w == s) return true;
  return false;
}

const RtcwMpWeaponRow& row_of(int32_t w) { return rtcw_mp_weapon(w); }

bool thrown(int32_t w) {
  return one_of(w, {kRtcwMpWeaponGrenadeLauncher, kRtcwMpWeaponGrenadePineapple,
                    kRtcwMpWeaponDynamite, kRtcwMpWeaponDynamite2});
}
bool dynamite(int32_t w) { return w == kRtcwMpWeaponDynamite || w == kRtcwMpWeaponDynamite2; }
bool scoped(int32_t w) {
  return one_of(w, {kRtcwMpWeaponSniperrifle, kRtcwMpWeaponSnooperscope, kRtcwMpWeaponFg42scope});
}
// The weapons a player may leave to reload by hand (the player's own setting says).
bool reloads_by_choice(int32_t w) {
  return one_of(w, {kRtcwMpWeaponLuger, kRtcwMpWeaponColt, kRtcwMpWeaponMp40, kRtcwMpWeaponThompson,
                    kRtcwMpWeaponSten});
}

// The holdable items: fourteen, each used whole. 0: no such item.
int32_t holdable_uses(int32_t h) { return h >= 1 && h <= 14 ? 1 : 0; }
constexpr int32_t kHoldBook1 = 8, kHoldBook3 = 10;

// Two colts fire in turn: true when the pair's own clip has the turn (the count of both, odd or
// even, says which hand).
bool pair_turn(const RtcwPlayerState& ps) {
  if (ps.weapon != kRtcwMpWeaponAkimbo) return false;
  const int32_t pair = ps.ammo_clip[kRtcwMpWeaponAkimbo], colt = ps.ammo_clip[kRtcwMpWeaponColt];
  return ((pair + colt) & 1) != 0 ? pair > colt : pair <= colt;
}

// HOW EACH WEAPON HANDLES. `steady`: how slowly a turn spoils the aim (0: the aim does not
// care); `kick`: the spread one shot adds (a third of it), `rifle_kick` the same away from the
// campaign (-1: the same), with a random 0..9 on top for the guns that fire in a stream.
struct Handling {
  int32_t weapon = 0;
  float steady = 0;
  int32_t kick = 0, rifle_kick = -1;
  bool random_kick = false;
};
constexpr Handling kHandling[] = {
    {kRtcwMpWeaponLuger, 0.5f, 35},
    {kRtcwMpWeaponSilencer, 0.5f, 35},
    {kRtcwMpWeaponAkimbo, 0.5f, 20},
    {kRtcwMpWeaponColt, 0.4f, 20},
    {kRtcwMpWeaponMauser, 0.5f, 50},
    {kRtcwMpWeaponGarand, 0.5f, 50},
    {kRtcwMpWeaponSniperrifle, 10.0f, 20, 100},
    {kRtcwMpWeaponSnooperscope, 8.0f, 10, 50},
    {kRtcwMpWeaponVenom, 0.9f, 10},
    {kRtcwMpWeaponVenomFull, 1.5f, 40},
    {kRtcwMpWeaponMp40, 0.6f, 15, -1, true},
    {kRtcwMpWeaponThompson, 0.6f, 15, -1, true},
    {kRtcwMpWeaponSten, 0.6f, 15, -1, true},
    {kRtcwMpWeaponFg42, 0.6f, 15, -1, true},
    {kRtcwMpWeaponFg42scope, 0.6f, 15, -1, true},
    {kRtcwMpWeaponBar, 1.0f, 15, -1, true},
    {kRtcwMpWeaponBar2, 1.0f, 15, -1, true},
};
Handling handling(int32_t w) {
  for (const Handling& h : kHandling)
    if (h.weapon == w) return h;
  return {};
}

// The gap after a shot: the weapon's own for every weapon a player fires, the tools' own, and a
// quarter second for the rest (the creatures' attacks; a second for the lopers').
int32_t gap_after_shot(int32_t w, int32_t ai) {
  switch (w) {
    case kRtcwMpWeaponPliers:
      return 50;
    case kRtcwMpWeaponMedkit:
    case kRtcwMpWeaponSmokeGrenade:
      return 1000;
    case kRtcwMpWeaponKnife:
    case kRtcwMpWeaponKnife2:
    case kRtcwMpWeaponSpeargun:
    case kRtcwMpWeaponSpeargunCo2:
    case kRtcwMpWeaponPanzerfaust:
    case kRtcwMpWeaponRocketLauncher:
    case kRtcwMpWeaponDynamite:
    case kRtcwMpWeaponDynamite2:
    case kRtcwMpWeaponGrenadeLauncher:
    case kRtcwMpWeaponGrenadePineapple:
    case kRtcwMpWeaponProx:
    case kRtcwMpWeaponFlamethrower:
    case kRtcwMpWeaponCross:
    case kRtcwMpWeaponLuger:
    case kRtcwMpWeaponColt:
    case kRtcwMpWeaponAkimbo:
    case kRtcwMpWeaponMauser:
    case kRtcwMpWeaponGarand:
    case kRtcwMpWeaponSniperrifle:
    case kRtcwMpWeaponSnooperscope:
    case kRtcwMpWeaponBar:
    case kRtcwMpWeaponBar2:
    case kRtcwMpWeaponFg42:
    case kRtcwMpWeaponFg42scope:
    case kRtcwMpWeaponMp40:
    case kRtcwMpWeaponThompson:
    case kRtcwMpWeaponSten:
    case kRtcwMpWeaponSilencer:
    case kRtcwMpWeaponVenom:
    case kRtcwMpWeaponVenomFull:
    case kRtcwMpWeaponArty:
    case kRtcwMpWeaponMedicSyringe:
    case kRtcwMpWeaponAmmo:
      return row_of(w).next_shot_ms;
    default:
      return ai == kAiLoper || ai == kAiSeaLoper ? 1000 : 250;
  }
}

// The time a change takes: a quarter second, a weapon's own other mode quicker (the silencer
// slower).
int32_t change_time(int32_t key, bool to_other_mode, bool raising) {
  if (!to_other_mode) return 250;
  switch (key) {
    case kRtcwMpWeaponLuger:
    case kRtcwMpWeaponFg42:
    case kRtcwMpWeaponFg42scope:
      return 50;
    case kRtcwMpWeaponSilencer:
      return raising ? 1190 : 1200;
    default:
      return 250;
  }
}

struct Hands {
  RtcwPlayerState& ps;
  RtcwMoveKeep& keep;
  const RtcwMove& m;
  const RtcwMoveRules& rules;
  const RtcwBodyAnim& anim;

  bool campaign() const { return rules.game_type == kRtcwGameSingle; }
  bool trigger() const { return (m.cmd.buttons & kRtcwButtonAttack) != 0; }

  void body(int32_t event, bool keep_going, bool force) const {
    if (anim.event != nullptr) anim.event(anim.ctx, ps, event, keep_going, force);
  }
  void start(int32_t a) const {
    if (ps.move_type >= kMoveDead || keep.weapon_anim_timer > 0 || m.cmd.weapon == 0) return;
    ps.weapon_anim = ((ps.weapon_anim & kRtcwAnimToggle) ^ kRtcwAnimToggle) | a;
  }
  void carry_on(int32_t a) const {
    if (m.cmd.weapon == 0 || (ps.weapon_anim & ~kRtcwAnimToggle) == a) return;
    if (keep.weapon_anim_timer > 0) return;
    start(a);
  }

  int32_t& clip(int32_t w) const { return ps.ammo_clip[row_of(w).clip_of]; }
  int32_t& reserve(int32_t w) const { return ps.ammo[row_of(w).ammo_of]; }
  int32_t left_to_fire(int32_t w) const { return m.no_weapon_clips ? reserve(w) : clip(w); }
  bool dry(int32_t w) const { return left_to_fire(w) == 0; }
  // Spent from the reserve when the server keeps no clips; two colts spend from the hand whose
  // turn it is.
  void spend(int32_t w, int32_t n) const {
    if (m.no_weapon_clips) {
      reserve(w) -= n;
      return;
    }
    int32_t slot = row_of(w).clip_of;
    if (w == kRtcwMpWeaponAkimbo && !pair_turn(ps)) slot = kRtcwMpWeaponColt;
    ps.ammo_clip[slot] -= n;
  }

  // The mounted gun: fires every tenth of a second while the trigger is down.
  void mounted_gun(int32_t msec) const {
    if (!trigger()) return;
    if (ps.weapon_time > 0) {
      ps.weapon_time = ps.weapon_time > msec ? ps.weapon_time - msec : 0;
      return;
    }
    rtcw_add_event(ps, kRtcwMpEventFireMountedGun);
    ps.weapon_time += kMountedGunGap;
    body(kRtcwBodyFire, false, true);
    ps.view_locked = kLockJitter;
  }

  void cool(float frame_s) const {
    for (int32_t w = 0; w < kWeaponCount; ++w) {
      if (!holds(ps, w) || keep.weapon_heats[w] == 0) continue;
      const float cooled = float(row_of(w).cool_per_s) * frame_s;
      keep.weapon_heats[w] = to_whole(float(keep.weapon_heats[w]) - cooled);
      if (keep.weapon_heats[w] < 0) keep.weapon_heats[w] = 0;
    }
    if (ps.weapon != 0)
      ps.weapon_heat = to_whole(float(keep.weapon_heats[ps.weapon]) /
                                float(row_of(ps.weapon).heat_most_ms) * 255.0f);
  }

  bool use_item() const {
    if ((m.cmd.buttons & kRtcwButtonUseHoldable) == 0) {
      ps.move_flags &= ~kRtcwFlagUseItemHeld;
      return false;
    }
    if ((ps.move_flags & kRtcwFlagUseItemHeld) != 0) return false;
    ps.move_flags |= kRtcwFlagUseItemHeld;
    const int32_t h = m.cmd.holdable;
    if (h == 0) {
      rtcw_add_event(ps, kRtcwMpEventUseItem0);
      return true;
    }
    const int32_t uses = holdable_uses(h);
    if (uses == 0 || ps.holdable[h] < uses) return true;
    rtcw_add_event(ps, kRtcwMpEventUseItem0 + h);
    if (h < kHoldBook1 || h > kHoldBook3) ps.holdable[h] -= uses;  // books are kept
    if (ps.holdable[h] <= 0) rtcw_add_event(ps, kRtcwMpEventNoItem);
    return true;
  }

  // A held fuse. Dynamite's counts up (away from the campaign it starts as a five-second
  // charge); a grenade's counts down and is thrown by itself a tenth of a second before it goes.
  // True when it ended the step.
  bool burn_fuse(int32_t msec) const {
    if (ps.grenade_time_left <= 0) return false;
    if (dynamite(ps.weapon)) {
      ps.grenade_time_left += msec;
      if (!campaign() && ps.grenade_time_left < 5000) ps.grenade_time_left = 5000;
    } else {
      ps.grenade_time_left -= msec;
      if (ps.grenade_time_left <= 100) {
        ps.grenade_time_left = 100;
        rtcw_add_event(ps, kRtcwMpEventFire);
        ps.weapon_time = 1600;
        return true;
      }
    }
    if (trigger()) return true;
    if (ps.weapon_delay == row_of(ps.weapon).ready_ms) body(kRtcwBodyFire, false, true);
    return false;
  }

  void begin_change(int32_t from, int32_t to) const {
    if (to <= 0 || to >= kWeaponCount || !holds(ps, to)) return;
    if (ps.weapon_state == kRtcwMpHandsDropping || ps.grenade_time_left > 0) return;
    const bool other_mode = to == row_of(from).alternate;
    const bool creature = one_of(to, {kRtcwMpWeaponGauntlet, kRtcwMpWeaponMonsterAttack1,
                                      kRtcwMpWeaponMonsterAttack2, kRtcwMpWeaponMonsterAttack3});
    if (!creature) {
      if (thrown(to)) ps.grenade_time_left = 0;
      if (ps.ai_character == 0) rtcw_add_event(ps, kRtcwMpEventChangeWeapon);
      start(other_mode ? kRtcwHandsAltFrom : kRtcwHandsDrop);
    }
    body(kRtcwBodyDropWeapon, false, false);
    ps.weapon_state = kRtcwMpHandsDropping;
    ps.weapon_time +=
        rtcw_worn_change_ms(m.worn, from, false, change_time(from, other_mode, false));
  }

  void finish_change() const {
    int32_t to = m.cmd.weapon;
    if (to < 0 || to >= kWeaponCount || !holds(ps, to)) to = 0;
    const int32_t from = ps.weapon;
    ps.weapon = to;
    ps.weapon_state = kRtcwMpHandsRaising;
    if (to == kRtcwMpWeaponSniperrifle || to == kRtcwMpWeaponSnooperscope) {
      ps.aim_spread = 255;  // a scope comes up at its least steady
      keep.aim_spread_float = 255.0f;
    }
    if (from == to) return;
    const bool other_mode = to == row_of(from).alternate;
    ps.weapon_time += rtcw_worn_change_ms(m.worn, to, true, change_time(to, other_mode, true));
    if (anim.condition != nullptr) anim.condition(anim.ctx, ps.client, kRtcwCondWeapons, to);
    body(kRtcwBodyRaiseWeapon, false, false);
    start(other_mode ? kRtcwHandsAltTo : kRtcwHandsRaise);
  }

  void begin_reload(int32_t w) const {
    if (ps.weapon_state != kRtcwMpHandsReady && ps.weapon_state != kRtcwMpHandsFiring) return;
    if (w < kRtcwMpWeaponKnife || w > kRtcwMpWeaponDynamite2) return;
    if ((ps.entity_flags & kEfMelee) != 0 || ps.lean != 0) return;
    if (!thrown(w)) body(kRtcwBodyReload, false, true);
    carry_on(kRtcwHandsReload1);
    const int32_t reload = row_of(w).reload_ms;
    if (ps.weapon_state == kRtcwMpHandsReady)
      ps.weapon_time += reload;
    else if (ps.weapon_time < reload)
      ps.weapon_time = reload;
    ps.weapon_state = kRtcwMpHandsReloading;
    rtcw_add_event(ps, kRtcwMpEventFillClip);
  }

  void refill(int32_t w) const {
    int32_t& from = reserve(w);
    int32_t& into = clip(w);
    int32_t moved = row_of(w).clip_most - into;
    if (from < moved) moved = from;
    if (moved != 0) from -= moved, into += moved;
    if (w == kRtcwMpWeaponAkimbo) refill(kRtcwMpWeaponColt);
  }

  // Hands busy with a change, a readying or a reload take no reload now.
  bool busy() const {
    return one_of(ps.weapon_state, {kRtcwMpHandsRaising, kRtcwMpHandsDropping, kRtcwMpHandsReadying,
                                    kRtcwMpHandsRelaxing, kRtcwMpHandsReloading});
  }

  // An empty clip with rounds behind it reloads by itself, unless the player keeps that weapon
  // to reload by hand; asked for, a reload happens when it would load something; otherwise two
  // colts look at the second one too.
  void consider_reload(int32_t w) const {
    if (m.no_weapon_clips || busy()) return;
    const bool asked = (m.cmd.weapon_buttons & kRtcwWeaponReload) != 0;
    const int32_t in_clip = clip(w), behind = reserve(w);
    const bool emptied = in_clip == 0 && behind != 0 && (m.auto_reload || !reloads_by_choice(w));
    if (emptied || (asked && behind != 0 && in_clip < row_of(w).clip_most))
      begin_reload(w);
    else if (!asked && w == kRtcwMpWeaponAkimbo)
      consider_reload(kRtcwMpWeaponColt);
  }

  // The class weapons wait for their charge (the panzerfaust's is the lieutenant's for one).
  bool charging() const {
    if (rules.game_type < kGameWolf) return false;
    const int32_t since = m.cmd.server_time - ps.class_weapon_time;
    switch (ps.weapon) {
      case kRtcwMpWeaponPanzerfaust:
        return since < (ps.stats[kRtcwStatPlayerClass] == kClassLieutenant
                            ? rules.lieutenant_charge_ms
                            : rules.soldier_charge_ms);
      case kRtcwMpWeaponDynamite:
        return since < rules.engineer_charge_ms;
      case kRtcwMpWeaponMedkit:
        return float(since) < float(rules.medic_charge_ms) * 0.25f;
      case kRtcwMpWeaponAmmo:
        return float(since) < float(rules.lieutenant_charge_ms) * 0.25f;
      case kRtcwMpWeaponSmokeGrenade:
        return float(since) < float(rules.lieutenant_charge_ms) * 0.5f;
      default:
        return false;
    }
  }

  // What keeps the trigger from firing: a lean (but for a grenade), a zoom (which away from the
  // campaign fires the binoculars' marker instead), water over the head (but for the knives and
  // what is thrown).
  bool held_back(int32_t water_level) const {
    const int32_t w = ps.weapon;
    if (ps.lean != 0 && w != kRtcwMpWeaponGrenadeLauncher && w != kRtcwMpWeaponGrenadePineapple)
      return true;
    if ((ps.entity_flags & kEfZooming) != 0) {
      if (!campaign()) {
        ps.weapon_time += 500;
        rtcw_add_event(ps, kRtcwMpEventFire);
      }
      return true;
    }
    if (water_level == 3 && w != kRtcwMpWeaponKnife && w != kRtcwMpWeaponKnife2 && !thrown(w)) {
      rtcw_add_event(ps, kRtcwMpEventNoFireUnderwater);
      ps.weapon_time = 500;
      return true;
    }
    return false;
  }

  // A tapped pistol fires again sooner away from the campaign.
  void tapped_pistol() const {
    if (ps.weapon != kRtcwMpWeaponLuger && ps.weapon != kRtcwMpWeaponColt) return;
    if (keep.released_fire == 0) {
      if (!trigger()) keep.released_fire = 1;
    } else if (trigger() && ps.weapon_time <= 150) {
      ps.weapon_time = 0;
    }
  }

  // The weapon comes up before its first shot; the weapons that fire in a stream carry their
  // body's fire animation on, and the knives and grenades have their own.
  void raise_to_fire(bool delayed, bool firing) const {
    const int32_t w = ps.weapon;
    const int32_t ready = row_of(w).ready_ms;
    if (one_of(w, {kRtcwMpWeaponKnife, kRtcwMpWeaponKnife2, kRtcwMpWeaponGauntlet})) {
      if (!delayed) body(kRtcwBodyFire, false, false);
      return;
    }
    if (thrown(w)) {
      if (delayed) return;
      if (ps.ai_character != 0) {
        body(kRtcwBodyFire, true, true);
      } else if (left_to_fire(w) != 0) {  // the player lights the fuse and holds it
        ps.grenade_time_left = dynamite(w) ? 50 : 4000;
        start(kRtcwHandsAttack1);
      }
      ps.weapon_delay = ready;
      return;
    }
    const bool stream =
        one_of(w, {kRtcwMpWeaponMp40, kRtcwMpWeaponThompson, kRtcwMpWeaponSten, kRtcwMpWeaponVenom,
                   kRtcwMpWeaponBar, kRtcwMpWeaponBar2, kRtcwMpWeaponFg42, kRtcwMpWeaponFg42scope,
                   kRtcwMpWeaponMedkit, kRtcwMpWeaponPliers, kRtcwMpWeaponSmokeGrenade});
    if (firing) {
      body(kRtcwBodyFire, stream, true);
      return;
    }
    if (stream && ps.ai_character == kAiProtoSoldier && w == kRtcwMpWeaponVenom) {
      ps.weapon_delay = 150;  // the proto soldier's venom spins up fast
      return;
    }
    if (w == kRtcwMpWeaponPanzerfaust && !campaign()) rtcw_add_event(ps, kRtcwMpEventSpinUp);
    ps.weapon_delay = ready;
  }

  void out_of_rounds(int32_t w, int32_t needed) const {
    bool reload = needed <= reserve(w);
    const bool asked = (m.cmd.weapon_buttons & kRtcwWeaponReload) != 0;
    if (!m.auto_reload && reloads_by_choice(w) && !asked) reload = false;
    if ((ps.entity_flags & kEfMelee) != 0 || scoped(w)) reload = false;
    const bool quiet = thrown(w) || w == kRtcwMpWeaponGauntlet || w == kRtcwMpWeaponMonsterAttack1;
    if (!quiet) rtcw_add_event(ps, reload ? kRtcwMpEventEmptyClip : kRtcwMpEventNoAmmo);
    if (reload) {
      carry_on(kRtcwHandsReload1);
    } else {
      carry_on(kRtcwHandsIdle1);
      ps.weapon_time += 500;
    }
  }

  void fire(bool delayed) const {
    const int32_t w = ps.weapon;
    const RtcwMpWeaponRow& row = row_of(w);
    raise_to_fire(
        delayed, ps.weapon_state == kRtcwMpHandsFiring || ps.weapon_state == kRtcwMpHandsFiringAlt);
    ps.weapon_state = kRtcwMpHandsFiring;

    if (w != 0 && row.uses > left_to_fire(w)) {
      out_of_rounds(w, row.uses);
      return;
    }
    if (ps.weapon_delay > 0) return;  // readying: the shot goes when the delay runs out

    if (left_to_fire(w) != -1 && ps.persistant[kPersMountedGun] == 0) spend(w, row.uses);
    if (row.heat_most_ms != 0) keep.weapon_heats[w] += row.next_shot_ms;

    const bool last = dry(w);
    const int32_t shot = w == kRtcwMpWeaponAkimbo
                             ? (pair_turn(ps) ? kRtcwHandsAttack2 : kRtcwHandsAttack1)
                         : last ? kRtcwHandsAttackLast
                                : kRtcwHandsAttack1;
    if (one_of(w, {kRtcwMpWeaponVenom, kRtcwMpWeaponMp40, kRtcwMpWeaponThompson, kRtcwMpWeaponSten,
                   kRtcwMpWeaponMedkit, kRtcwMpWeaponPliers, kRtcwMpWeaponSmokeGrenade}))
      carry_on(shot);
    else
      start(shot);
    // Away from the campaign the one-shot class weapons go back to the sidearm.
    if (!campaign() &&
        one_of(w, {kRtcwMpWeaponPanzerfaust, kRtcwMpWeaponSmokeGrenade, kRtcwMpWeaponDynamite}))
      rtcw_add_event(ps, kRtcwMpEventNoAmmo);
    rtcw_add_event(ps, last ? kRtcwMpEventFireLast : kRtcwMpEventFire);
    keep.released_fire = 0;
    keep.last_fire_time = m.cmd.server_time;
    after_shot(w);
    switch_away_if_spent();
  }

  void after_shot(int32_t w) const {
    const RtcwMpWeaponRow& row = row_of(w);
    const Handling k = handling(w);
    int32_t gap = gap_after_shot(w, ps.ai_character);
    int32_t kick = k.rifle_kick >= 0 && !campaign() ? k.rifle_kick : k.kick;
    if (k.random_kick && m.dice.roll != nullptr) kick += m.dice.roll(m.dice.ctx) % 10;
    if (w == kRtcwMpWeaponSniperrifle && !campaign())
      keep.block_center_view_time = m.cmd.server_time + 1000;  // no centring the view past it
    if (row.heat_most_ms != 0 && keep.weapon_heats[w] != 0 &&
        keep.weapon_heats[w] >= row.heat_most_ms) {
      keep.weapon_heats[w] = row.heat_most_ms;
      rtcw_add_event(ps, kRtcwMpEventOverheat);
      gap = 2000;
    }
    if (ps.powerups[kPowerHaste] != 0) gap = int32_t(double(gap) / 1.3);
    keep.aim_spread_float = float(double(keep.aim_spread_float) + 3.0 * kick);
    if (keep.aim_spread_float > 255) keep.aim_spread_float = 255;
    ps.aim_spread = to_whole(keep.aim_spread_float);
    ps.weapon_time += gap;
  }

  // The last grenade or stick of dynamite gone: the weapon is taken and put away.
  void switch_away_if_spent() const {
    const int32_t w = ps.weapon;
    if (!thrown(w) || clip(w) != 0 || reserve(w) != 0) return;
    ps.weapons[w >> 5] &= ~(1 << (w & 31));
    rtcw_add_event(ps, kRtcwMpEventNoAmmo);
  }
};

}  // namespace

void rtcw_hands_step_mp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                        const RtcwMoveRules& rules, const RtcwBodyAnim& anim, int32_t msec,
                        int32_t water_level) {
  const Hands h{ps, keep, m, rules, anim};
  if ((ps.move_flags & kRtcwFlagRespawned) != 0 || ps.persistant[kPersTeam] == kTeamSpectator ||
      ps.stats[kRtcwStatHealth] <= 0)
    return;
  if (ps.persistant[kPersMountedGun] != 0) {
    h.mounted_gun(msec);
    return;
  }

  // Another game's weapon (a zoom's trigger stays this one's own).
  const RtcwWornArm* worn =
      (ps.entity_flags & kEfZooming) != 0 ? nullptr : rtcw_worn_arm(m.worn, ps.weapon);

  if (worn == nullptr || worn->run < 0) keep.run_frame = 0;

  // The clocks.
  if (keep.venom_time > 0) keep.venom_time -= msec;
  h.cool(float(msec * 0.001));
  if (h.use_item()) return;
  if (worn != nullptr) rtcw_worn_press(*m.worn, ps, keep, m.cmd.buttons);
  if (worn == nullptr && thrown(ps.weapon) && h.burn_fuse(msec)) return;
  bool delayed = false;
  if (ps.weapon_delay > 0) {
    ps.weapon_delay -= msec;
    if (ps.weapon_delay <= 0) {
      ps.weapon_delay = 0;
      const bool venom = ps.weapon == kRtcwMpWeaponVenom || ps.weapon == kRtcwMpWeaponVenomFull;
      delayed = !(venom && ps.weapon_state == kRtcwMpHandsFiring);
    }
  }
  if (ps.weapon_state == kRtcwMpHandsRelaxing) {
    ps.weapon_state = kRtcwMpHandsReady;
    return;
  }
  if (ps.weapon_time > 0) {
    ps.weapon_time = ps.weapon_time > msec ? ps.weapon_time - msec : 0;
    if (worn == nullptr && !h.campaign()) h.tapped_pistol();
  }

  // A change of weapon, a reload.
  const bool firing =
      ps.weapon_state == kRtcwMpHandsFiring || ps.weapon_state == kRtcwMpHandsFiringAlt;
  if ((ps.weapon_time <= 0 || (!firing && ps.weapon_delay <= 0)) && keep.run_frame == 0 &&
      ps.weapon != m.cmd.weapon)
    h.begin_change(ps.weapon, m.cmd.weapon);
  if (worn == nullptr) h.consider_reload(ps.weapon);
  if (ps.weapon_time > 0 || ps.weapon_delay > 0) return;

  if (ps.weapon_state == kRtcwMpHandsReloading) {
    h.refill(ps.weapon);
    ps.weapon_state = kRtcwMpHandsReady;
  }
  if (ps.weapon_state == kRtcwMpHandsDropping) {
    h.finish_change();
    return;
  }
  if (ps.weapon_state == kRtcwMpHandsRaising) {
    ps.weapon_state = kRtcwMpHandsReady;
    h.start(kRtcwHandsIdle1);
    return;
  }
  if (worn != nullptr) {
    rtcw_worn_trigger(ps, keep, m, rules, anim, *worn);
    return;
  }
  if (ps.weapon == 0 || h.charging()) return;

  // The trigger.
  if (!h.trigger() && !delayed) {
    ps.weapon_time = 0;
    ps.weapon_delay = 0;
    if (firing) h.carry_on(kRtcwHandsIdle1);
    ps.weapon_state = kRtcwMpHandsReady;
    return;
  }
  if (h.held_back(water_level)) return;
  h.fire(delayed);
}

void rtcw_aim_spread_mp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m) {
  if ((ps.entity_flags & kEfZooming) != 0) {
    ps.aim_spread = 255;
    keep.aim_spread_float = 255;
    return;
  }
  const auto turn = [](int32_t a) { return double(a) * (360.0 / 65536); };
  const float command_s = float(double(m.cmd.server_time - m.old_cmd.server_time) / 1000.0);
  float steady = handling(ps.weapon).steady;
  float grow = 0, settle = 200.0f;
  if (steady != 0) {
    if ((ps.entity_flags & kEfCrouching) != 0) steady = float(double(steady) * 0.5);
    settle = command_s * 200.0f / steady;
    // A rifle's scope minds how fast the player moves; every other weapon how fast the view turns.
    float moved = 0;
    const bool rifle =
        ps.weapon == kRtcwMpWeaponSniperrifle || ps.weapon == kRtcwMpWeaponSnooperscope;
    for (int i = 0; i < 2; ++i)
      moved =
          rifle
              ? float(double(moved) + std::abs(double(ps.velocity[i])))
              : float(double(moved) + std::abs(turn(m.cmd.angles[i]) - turn(m.old_cmd.angles[i])));
    float rate = moved / command_s;
    rate -= 30.0f / steady;
    const float range = 120.0f / steady;
    if (rate <= 0)
      rate = 0;
    else if (rate > range)
      rate = range;
    rate = rate / range;
    grow = float(to_whole(command_s * rate * 800.0f));
  }
  keep.aim_spread_float += grow - settle;
  if (keep.aim_spread_float < 0) keep.aim_spread_float = 0;
  if (keep.aim_spread_float > 255) keep.aim_spread_float = 255;
  ps.aim_spread = to_whole(keep.aim_spread_float);
}

int32_t rtcw_left_to_fire_mp(const RtcwPlayerState& ps, bool no_weapon_clips) {
  const RtcwMpWeaponRow& row = row_of(ps.weapon);
  return no_weapon_clips ? ps.ammo[row.ammo_of] : ps.ammo_clip[row.clip_of];
}

}  // namespace ge::classic