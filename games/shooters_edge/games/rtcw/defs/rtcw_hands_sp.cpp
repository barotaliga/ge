// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (each weapon's handling: how a turn spreads its aim and how far a shot kicks it, numbers the
// game fixes)
//
// Return to Castle Wolfenstein's weapon in the hands, single player's weapons and rules
// (rtcw_hands.hpp). Each weapon's handling, recoil and timings are tables below; the step reads
// them in phases: what stops the hands, the clocks, the change of weapon, the reload, the shot.
//
// ge:summary Return to Castle Wolfenstein's single player weapon step and aim spread
// ge:keywords rtcw hands weapon-step single-player reload fire heat grenade-fuse akimbo
// ge:skill shooter classic
// ge:test tests/rtcw_hands_test.cpp
#include <cmath>
#include <cstdint>
#include <limits>

#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace ge::classic {

namespace {

// Entity flags the hands read.
constexpr int32_t kEfCrouching = 32, kEfMelee = 2048, kEfZooming = 0x400000;
// The player's kept values: the team (3 a spectator) and the mounted gun held.
constexpr int kPersTeam = 3, kTeamSpectator = 3, kPersMountedGun = 14;
// The characters whose weapons the hands treat apart.
constexpr int32_t kAiLoper = 6, kAiSuperSoldier = 11, kAiProtoSoldier = 13;
constexpr int32_t kMoveDead = 3;
constexpr int32_t kGameWolf = 5;
constexpr int32_t kNoGround = 1023;
constexpr int32_t kWeaponCount = kRtcwWeaponCount;

// A float turned to a whole number as the game's machines turn one: toward zero, and the one
// number every out-of-range or undefined value becomes.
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

bool thrown(int32_t w) {
  return one_of(w, {kRtcwWeaponGrenadeLauncher, kRtcwWeaponGrenadePineapple, kRtcwWeaponDynamite});
}
bool scoped(int32_t w) {
  return one_of(w, {kRtcwWeaponSniperrifle, kRtcwWeaponSnooperscope, kRtcwWeaponFg42scope});
}

// The list a weapon's clip and its reserve are kept in (the item that gives the weapon says).
int32_t clip_slot(int32_t w) { return rtcw_sp_clip_slot(w); }
int32_t ammo_slot(int32_t w) { return rtcw_sp_ammo_slot(w); }

// Two colts fire in turn: true when the right hand's colt (the pair's own clip) fires next.
bool right_hand_turn(int32_t weapon, int32_t pair_clip, int32_t colt_clip) {
  if (weapon != kRtcwWeaponAkimbo || pair_clip == 0) return false;
  if (colt_clip == 0) return true;
  return ((pair_clip + colt_clip) & 1) == 0;
}

constexpr float kSettles = 200;     // of the aim's spread, a second, over how steady the gun is
constexpr double kKickSpreads = 3;  // the spread a point of kick adds
constexpr int32_t kKickDice = 10;   // a submachine gun's kick: up to one less than this more

// HOW EACH WEAPON HANDLES. `steady`: how slowly a turn spoils the aim (0: the aim does not care),
// `kick`: the spread one shot adds (a third of it), `rifle_kick` the same away from the
// campaign (-1: the same). A submachine gun's kick has a random part of 0..9 on top.
struct Handling {
  int32_t weapon = 0;
  float steady = 0;
  int32_t kick = 0, rifle_kick = -1;
  bool random_kick = false;
};
constexpr Handling kHandling[] = {
    {kRtcwWeaponLuger, 0.5f, 35},
    {kRtcwWeaponSilencer, 0.5f, 35},
    {kRtcwWeaponAkimbo, 0.5f, 20},
    {kRtcwWeaponColt, 0.4f, 20},
    {kRtcwWeaponVenom, 0.9f, 10},
    {kRtcwWeaponSniperrifle, 10.0f, 20, 100},
    {kRtcwWeaponSnooperscope, 8.0f, 10, 50},
    {kRtcwWeaponMauser, 0.5f, 50},
    {kRtcwWeaponGarand, 0.5f, 50},
    {kRtcwWeaponMp40, 0.5f, 15, -1, true},
    {kRtcwWeaponFg42, 0.9f, 15, -1, true},
    {kRtcwWeaponFg42scope, 0.7f, 10},
    {kRtcwWeaponThompson, 0.4f, 15, -1, true},
    {kRtcwWeaponSten, 0.6f, 15, -1, true},
    {kRtcwWeaponPanzerfaust, 0.6f, 30},
};
Handling handling(int32_t w) {
  for (const Handling& h : kHandling)
    if (h.weapon == w) return h;
  return {};
}

// The gap after a shot: the weapon's own, or a quarter second for the bare hands and the
// creatures' attacks (a second for the loper's).
int32_t gap_after_shot(int32_t w, int32_t ai) {
  switch (w) {
    case kRtcwWeaponKnife:
    case kRtcwWeaponDynamite:
    case kRtcwWeaponGrenadeLauncher:
    case kRtcwWeaponGrenadePineapple:
    case kRtcwWeaponFlamethrower:
    case kRtcwWeaponPanzerfaust:
    case kRtcwWeaponLuger:
    case kRtcwWeaponColt:
    case kRtcwWeaponAkimbo:
    case kRtcwWeaponMauser:
    case kRtcwWeaponGarand:
    case kRtcwWeaponSniperrifle:
    case kRtcwWeaponSnooperscope:
    case kRtcwWeaponFg42scope:
    case kRtcwWeaponFg42:
    case kRtcwWeaponMp40:
    case kRtcwWeaponThompson:
    case kRtcwWeaponSten:
    case kRtcwWeaponSilencer:
    case kRtcwWeaponVenom:
      return rtcw_sp_weapon(w).next_shot_ms;
    case kRtcwWeaponClassSpecial:
      return 50;
    default:
      return ai == kAiLoper ? 1000 : 250;
  }
}

// The time a change of weapon takes: a quarter second, but a weapon's own other mode is quicker
// (the silencer slower). `from` is the weapon being lowered or raised from, `to` the one coming.
int32_t change_time(int32_t key, bool to_other_mode, bool raising) {
  if (!to_other_mode) return 250;
  switch (key) {
    case kRtcwWeaponLuger:
    case kRtcwWeaponFg42:
    case kRtcwWeaponFg42scope:
      return 50;
    case kRtcwWeaponSilencer:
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

  void body(int32_t event, bool keep_going, bool force) const {
    if (anim.event != nullptr) anim.event(anim.ctx, ps, event, keep_going, force);
  }
  // The machine guns: holding the trigger carries their fire animation on.
  static bool burst(int32_t w) {
    return one_of(w, {kRtcwWeaponMp40, kRtcwWeaponThompson, kRtcwWeaponSten, kRtcwWeaponVenom,
                      kRtcwWeaponFg42, kRtcwWeaponFg42scope});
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

  // What is left to fire, and spending it: from the clip, or the reserve when the server has
  // weapons fire from it. Two colts fire from the hand whose turn it is.
  int32_t& loaded(int32_t w, int32_t turn_of) const {
    if (m.no_weapon_clips) return ps.ammo[ammo_slot(w)];
    int32_t slot = clip_slot(w);
    if (w == kRtcwWeaponAkimbo &&
        !right_hand_turn(turn_of, ps.ammo_clip[kRtcwWeaponAkimbo], ps.ammo_clip[kRtcwWeaponColt]))
      slot = kRtcwWeaponColt;
    return ps.ammo_clip[slot];
  }
  int32_t left_to_fire(int32_t w) const { return loaded(w, ps.weapon); }
  void spend(int32_t w, int32_t n) const { loaded(w, w) -= n; }
  bool dry(int32_t w) const {
    return m.no_weapon_clips ? ps.ammo[ammo_slot(w)] == 0 : ps.ammo_clip[clip_slot(w)] == 0;
  }

  void cool(float frame_s) const {
    for (int32_t w = 0; w < kWeaponCount; ++w) {
      if (!holds(ps, w) || keep.weapon_heats[w] == 0) continue;
      const float cooled = float(rtcw_sp_weapon(w).cool_per_s) * frame_s;
      keep.weapon_heats[w] = to_whole(float(keep.weapon_heats[w]) - cooled);
      if (keep.weapon_heats[w] < 0) keep.weapon_heats[w] = 0;
    }
    if (ps.weapon != 0)
      ps.weapon_heat = to_whole(float(keep.weapon_heats[ps.weapon]) /
                                float(rtcw_sp_weapon(ps.weapon).heat_most_ms) * 255.0f);
  }

  // The holdable item named in the command, used once a press. True when the press used the
  // step.
  bool use_item() const {
    if ((m.cmd.buttons & kRtcwButtonUseHoldable) == 0) {
      ps.move_flags &= ~kRtcwFlagUseItemHeld;
      return false;
    }
    if ((ps.move_flags & kRtcwFlagUseItemHeld) != 0) return false;
    ps.move_flags |= kRtcwFlagUseItemHeld;
    const int32_t h = m.cmd.holdable;
    if (h == 0) {
      rtcw_add_event(ps, kRtcwSpEventUseItem0);
      return true;
    }
    const int32_t row = rtcw_sp_find_holdable_item(h);
    if (row == 0 || h >= kRtcwListEntries) return true;
    const int32_t uses = rtcw_sp_items()[size_t(row)].quantity;
    if (ps.holdable[h] < uses) return true;
    rtcw_add_event(ps, kRtcwSpEventUseItem0 + h);
    const bool book = h >= kRtcwHoldBook1 && h <= kRtcwHoldBook3;  // books are kept
    if (!book) ps.holdable[h] -= uses;
    if (ps.holdable[h] <= 0) rtcw_add_event(ps, kRtcwSpEventNoItem);
    return true;
  }

  // A held grenade's fuse. True when it ended the step (the dynamite thrown at last, the grenade
  // gone off in the hand, or the button still down).
  bool burn_fuse(int32_t msec) const {
    if (ps.grenade_time_left <= 0) return false;
    if (ps.weapon == kRtcwWeaponDynamite) {
      ps.grenade_time_left += msec;
      if (rules.game_type != kRtcwGameSingle && ps.grenade_time_left < 5000)
        ps.grenade_time_left = 5000;  // away from the campaign dynamite is a long charge
      if (ps.grenade_time_left > 8000) {
        rtcw_add_event(ps, kRtcwSpEventFire);
        ps.weapon_time = 1600;
        spend(ps.weapon, 1);
        return true;
      }
    } else {
      ps.grenade_time_left -= msec;
      if (ps.grenade_time_left <= 0) {
        spend(ps.weapon, 1);
        rtcw_add_event(ps, kRtcwSpEventGrenadeSuicide);
        return true;
      }
    }
    if ((m.cmd.buttons & kRtcwButtonAttack) != 0) return true;
    if (ps.weapon_delay == rtcw_sp_weapon(ps.weapon).ready_ms) body(kRtcwBodyFire, false, true);
    return false;
  }

  void begin_change(int32_t from, int32_t to, bool then_reload) const {
    if (to < 0 || to >= kWeaponCount) return;
    if (to == 0 ? ps.ai_character == 0 && (ps.entity_flags & kRtcwFlagDead) == 0 : !holds(ps, to))
      return;
    if (ps.weapon_state == kRtcwSpHandsDropping || ps.weapon_state == kRtcwSpHandsDroppingToReload)
      return;
    if (ps.grenade_time_left > 0) return;     // a lit grenade stays in the hand
    if (ps.ai_character == 0 && from == 0) {  // empty hands take the weapon at once
      ps.weapon_delay = 0;
      ps.weapon_time = 0;
      ps.weapon_state = kRtcwSpHandsRaising;
      ps.weapon = to;
      return;
    }
    const bool other_mode = to == rtcw_sp_weapon_alternate(from);
    const bool spent_shown = !(thrown(from) || from == kRtcwWeaponPanzerfaust) ||
                             ps.ammo_clip[from] != 0;  // an empty launcher shows no drop
    const bool creature = one_of(to, {kRtcwWeaponGauntlet, kRtcwWeaponMonsterAttack1,
                                      kRtcwWeaponMonsterAttack2, kRtcwWeaponMonsterAttack3});
    if (!creature) {
      if (thrown(to)) ps.grenade_time_left = 0;
      if (ps.ai_character == 0) rtcw_add_event(ps, kRtcwSpEventChangeWeapon);
      if (other_mode)
        start(kRtcwHandsAltFrom);
      else if (spent_shown)
        start(kRtcwHandsDrop);
    }
    body(kRtcwBodyDropWeapon, false, false);
    ps.weapon_state = then_reload ? kRtcwSpHandsDroppingToReload : kRtcwSpHandsDropping;
    ps.weapon_time +=
        rtcw_worn_change_ms(m.worn, from, false, change_time(from, other_mode, false));
  }

  void finish_change() const {
    int32_t to = m.cmd.weapon;
    if (to < 0 || to >= kWeaponCount || !holds(ps, to)) to = 0;
    const int32_t from = ps.weapon;
    ps.weapon = to;
    ps.weapon_state = ps.weapon_state == kRtcwSpHandsDroppingToReload ? kRtcwSpHandsRaisingToReload
                                                                      : kRtcwSpHandsRaising;
    if (scoped(to)) {  // a scope comes up at its least steady
      ps.aim_spread = 255;
      keep.aim_spread_float = 255.0f;
    }
    if (from == to) return;
    const bool other_mode = to == rtcw_sp_weapon_alternate(from);
    ps.weapon_time += rtcw_worn_change_ms(m.worn, to, true, change_time(to, other_mode, true));
    if (anim.condition != nullptr) anim.condition(anim.ctx, ps.client, kRtcwCondWeapons, to);
    body(kRtcwBodyRaiseWeapon, false, false);
    start(other_mode ? kRtcwHandsAltTo : kRtcwHandsRaise);
  }

  void begin_reload(int32_t w) const {
    if (ps.weapon_state != kRtcwSpHandsReady && ps.weapon_state != kRtcwSpHandsFiring) return;
    if (w < kRtcwWeaponKnife || w > kRtcwWeaponDynamite) return;
    if ((ps.entity_flags & kEfMelee) != 0) return;  // a chair in the hands
    if (w == kRtcwWeaponKnife || w == kRtcwWeaponTesla) return;
    if (!thrown(w)) body(kRtcwBodyReload, false, true);
    carry_on(kRtcwHandsReload1);
    const int32_t reload = rtcw_sp_weapon(w).reload_ms;
    if (ps.weapon_state == kRtcwSpHandsReady)
      ps.weapon_time += reload;
    else if (ps.weapon_time < reload)
      ps.weapon_time = reload;  // a reload while the gun cools takes no longer than the reload
    ps.weapon_state = kRtcwSpHandsReloading;
    rtcw_add_event(ps, kRtcwSpEventFillClip);
  }

  void refill(int32_t w) const {
    int32_t& reserve = ps.ammo[ammo_slot(w)];
    int32_t& clip = ps.ammo_clip[clip_slot(w)];
    int32_t moved = rtcw_sp_weapon(w).clip_most - clip;
    if (reserve < moved) moved = reserve;
    if (moved != 0) reserve -= moved, clip += moved;
    if (w == kRtcwWeaponAkimbo) refill(kRtcwWeaponColt);
  }

  // Whether `w` wants a reload now: asked for (and it would load something), or its clip run dry
  // with rounds in reserve. A scope is never reloaded: asking lowers it to the rifle under it.
  void consider_reload(int32_t w) const {
    if (m.no_weapon_clips) return;
    switch (ps.weapon_state) {  // busy hands reload later
      case kRtcwSpHandsRaising:
      case kRtcwSpHandsRaisingToReload:
      case kRtcwSpHandsDropping:
      case kRtcwSpHandsDroppingToReload:
      case kRtcwSpHandsReadying:
      case kRtcwSpHandsRelaxing:
      case kRtcwSpHandsReloading:
        return;
      default:
        break;
    }
    const bool asked = (m.cmd.weapon_buttons & kRtcwWeaponReload) != 0;
    const int32_t reserve = ps.ammo[ammo_slot(w)];
    if (ps.ai_character == 0 && scoped(w)) {
      if (asked) begin_change(w, rtcw_sp_weapon_alternate(w), reserve != 0);
      return;
    }
    bool wanted = false;
    if (asked) {
      const int32_t colt = clip_slot(kRtcwWeaponColt);
      wanted = reserve != 0 &&
               (ps.ammo_clip[clip_slot(w)] < rtcw_sp_weapon(w).clip_most ||
                (w == kRtcwWeaponAkimbo && ps.ammo_clip[colt] < rtcw_sp_weapon(colt).clip_most));
    } else if (ps.ammo_clip[clip_slot(w)] == 0 && reserve != 0) {
      if (w == kRtcwWeaponAkimbo)
        wanted = ps.ammo_clip[kRtcwWeaponColt] == 0;  // the other colt still fires
      else if (w == kRtcwWeaponColt && ps.weapon == kRtcwWeaponAkimbo)
        wanted = ps.ammo_clip[kRtcwWeaponAkimbo] == 0;
      else
        wanted = true;
    }
    if (wanted) begin_reload(w);
  }

  // The button is down and nothing holds the shot: the weapon comes up, and fires once its
  // readying is over. `delayed`: the readying ran out this step.
  void fire(bool delayed, bool right_turn) const {
    const int32_t w = ps.weapon;
    const RtcwSpWeapon& row = rtcw_sp_weapon(w);
    const bool firing =
        ps.weapon_state == kRtcwSpHandsFiring || ps.weapon_state == kRtcwSpHandsFiringAlt;
    if (w == kRtcwWeaponKnife || w == kRtcwWeaponGauntlet) {
      if (!delayed) body(kRtcwBodyFire, false, false);
    } else if (thrown(w)) {
      if (!delayed) {
        if (ps.ai_character != 0) {
          body(kRtcwBodyFire, true, true);
        } else if (left_to_fire(w) != 0) {  // the player lights the fuse and holds it
          ps.grenade_time_left = w == kRtcwWeaponDynamite ? 50 : kRtcwGrenadeLitMs;
          start(kRtcwHandsAttack1);
        }
        ps.weapon_delay = row.ready_ms;
      }
    } else if (!firing) {
      ps.weapon_delay = ps.ai_character != 0 && w == kRtcwWeaponVenom ? 150 : row.ready_ms;
    } else {
      body(kRtcwBodyFire, burst(w), true);
    }
    ps.weapon_state = kRtcwSpHandsFiring;

    const int32_t needed = row.uses;
    if (w != 0 && needed > left_to_fire(w)) {
      out_of_rounds(w, needed);
      return;
    }
    if (ps.weapon_delay > 0) return;  // readying: the shot goes when the delay runs out

    if (left_to_fire(w) != -1 && ps.persistant[kPersMountedGun] == 0) spend(w, needed);
    if (row.heat_most_ms != 0) keep.weapon_heats[w] += row.next_shot_ms;

    const bool last = w != kRtcwWeaponAkimbo && dry(w);
    const int32_t shot = w == kRtcwWeaponAkimbo
                             ? (right_turn ? kRtcwHandsAttack1 : kRtcwHandsAttack2)
                         : last ? kRtcwHandsAttackLast
                                : kRtcwHandsAttack1;
    if (one_of(w, {kRtcwWeaponVenom, kRtcwWeaponMp40, kRtcwWeaponThompson, kRtcwWeaponSten}))
      carry_on(shot);
    else
      start(shot);
    rtcw_add_event(ps, w == kRtcwWeaponAkimbo
                           ? (right_turn ? kRtcwSpEventFire : kRtcwSpEventFireLeft)
                       : last ? kRtcwSpEventFireLast
                              : kRtcwSpEventFire);
    keep.released_fire = 0;
    keep.last_fire_time = m.cmd.server_time;

    after_shot(w, right_turn);
    switch_away_if_spent();
  }

  void out_of_rounds(int32_t w, int32_t needed) const {
    bool reload =
        needed <= ps.ammo[ammo_slot(w)] && (ps.entity_flags & kEfMelee) == 0 && !scoped(w);
    const bool quiet = thrown(w) || w == kRtcwWeaponGauntlet || w == kRtcwWeaponMonsterAttack1;
    if (!quiet) rtcw_add_event(ps, reload ? kRtcwSpEventEmptyClip : kRtcwSpEventNoAmmo);
    if (reload) {
      carry_on(kRtcwHandsReload1);
    } else {
      carry_on(kRtcwHandsIdle1);
      ps.weapon_time += 500;
    }
  }

  void after_shot(int32_t w, bool right_turn) const {
    const RtcwSpWeapon& row = rtcw_sp_weapon(w);
    const Handling h = handling(w);
    int32_t gap = gap_after_shot(w, ps.ai_character);
    if (w == kRtcwWeaponAkimbo) {
      // The hand that fired leaves the other empty: the next shot waits for both turns.
      const int32_t pair = ps.ammo_clip[kRtcwWeaponAkimbo], colt = ps.ammo_clip[kRtcwWeaponColt];
      if ((pair == 0 && !right_turn) || (colt == 0 && right_turn)) gap = 2 * row.next_shot_ms;
    }
    int32_t kick = h.rifle_kick >= 0 && rules.game_type != kRtcwGameSingle ? h.rifle_kick : h.kick;
    if (h.random_kick && m.dice.roll != nullptr) kick += m.dice.roll(m.dice.ctx) % kKickDice;
    const bool tireless = ps.ai_character == kAiProtoSoldier || ps.ai_character == kAiSuperSoldier;
    if (!tireless && row.heat_most_ms != 0 && keep.weapon_heats[w] != 0 &&
        keep.weapon_heats[w] >= row.heat_most_ms) {
      keep.weapon_heats[w] = row.heat_most_ms;
      rtcw_add_event(ps, kRtcwSpEventOverheat);
      gap = 2000;  // an overheated gun rests two seconds
    }
    if (ps.powerups[kRtcwPowerHaste] != 0) gap = int32_t(double(gap) / 1.3);
    keep.aim_spread_float = float(double(keep.aim_spread_float) + kKickSpreads * kick);
    if (keep.aim_spread_float > 255) keep.aim_spread_float = 255;
    ps.aim_spread = to_whole(keep.aim_spread_float);
    ps.weapon_time += gap;
  }

  // The last grenade, stick of dynamite or rocket gone: the weapon is put away (a thrown one is
  // taken from the player too).
  void switch_away_if_spent() const {
    const int32_t w = ps.weapon;
    if (!thrown(w) && w != kRtcwWeaponPanzerfaust) return;
    if (ps.ammo_clip[clip_slot(w)] != 0 || ps.ammo[ammo_slot(w)] != 0) return;
    if (thrown(w)) ps.weapons[w >> 5] &= ~(1 << (w & 31));
    rtcw_add_event(ps, kRtcwSpEventNoAmmo);
  }

  // What keeps the button from firing now: the level's reload, a zoom, a lean (but for what is
  // thrown), the water over the head (but for a knife or a grenade, which clicks and waits).
  bool held_back(int32_t water_level) const {
    if (rules.reloading || (ps.entity_flags & kEfZooming) != 0) return true;
    const int32_t w = ps.weapon;
    if (ps.lean != 0 && !thrown(w)) return true;
    if (water_level == 3 && w != kRtcwWeaponKnife && w != kRtcwWeaponGrenadeLauncher &&
        w != kRtcwWeaponGrenadePineapple) {
      rtcw_add_event(ps, kRtcwSpEventNoFireUnderwater);
      ps.weapon_time = 500;
      return true;
    }
    return false;
  }

  // Away from the campaign a pistol fires faster when its trigger is tapped.
  void tapped_pistol() const {
    const int32_t settle = ps.weapon == kRtcwWeaponLuger  ? 50
                           : ps.weapon == kRtcwWeaponColt ? 100
                                                          : -1;
    if (settle < 0) return;
    const bool trigger = (m.cmd.buttons & kRtcwButtonAttack) != 0;
    if (keep.released_fire != 0) {
      if (ps.weapon_time <= 150 && trigger) ps.weapon_time = 0;
    } else if (!trigger && ps.weapon_time >= settle) {
      keep.released_fire = 1;
    }
  }

  // Away from the campaign the class weapons wait for their charge.
  bool charging() const {
    if (rules.game_type != kGameWolf) return false;
    const int32_t since = m.cmd.server_time - ps.class_weapon_time;
    if (ps.weapon == kRtcwWeaponPanzerfaust) return since < rules.soldier_charge_ms;
    if (ps.weapon == kRtcwWeaponDynamite) return since < rules.engineer_charge_ms;
    return false;
  }
};

}  // namespace

void rtcw_hands_step_sp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                        const RtcwMoveRules& rules, const RtcwBodyAnim& anim, int32_t msec,
                        int32_t water_level) {
  const Hands h{ps, keep, m, rules, anim};
  if ((ps.move_flags & kRtcwFlagRespawned) != 0 || ps.persistant[kPersTeam] == kTeamSpectator)
    return;
  if (ps.stats[kRtcwStatHealth] <= 0) {
    ps.weapon = 0;
    return;
  }
  if (ps.persistant[kPersMountedGun] != 0) return;
  const bool right_turn =
      right_hand_turn(ps.weapon, ps.ammo_clip[kRtcwWeaponAkimbo], ps.ammo_clip[kRtcwWeaponColt]);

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
      // The shot goes now, but a spinning venom still firing has its own.
      delayed = !(ps.weapon == kRtcwWeaponVenom && ps.weapon_state == kRtcwSpHandsFiring);
    }
  }
  if (ps.weapon_state == kRtcwSpHandsRelaxing) {
    ps.weapon_state = kRtcwSpHandsReady;
    return;
  }
  if (ps.weapon_time > 0) {
    ps.weapon_time = ps.weapon_time > msec ? ps.weapon_time - msec : 0;
    if (worn == nullptr && rules.game_type != kRtcwGameSingle) h.tapped_pistol();
  }

  // A change of weapon begins when the hands are free; a reload when one is due.
  const bool firing =
      ps.weapon_state == kRtcwSpHandsFiring || ps.weapon_state == kRtcwSpHandsFiringAlt;
  if ((ps.weapon_time <= 0 || (!firing && ps.weapon_delay <= 0)) && keep.run_frame == 0 &&
      ps.weapon != m.cmd.weapon)
    h.begin_change(ps.weapon, m.cmd.weapon, false);
  if (worn == nullptr) h.consider_reload(ps.weapon);
  if (ps.weapon_time > 0 || ps.weapon_delay > 0) return;

  // What the hands were doing is done.
  if (ps.weapon_state == kRtcwSpHandsReloading) {
    h.refill(ps.weapon);
    ps.weapon_state = kRtcwSpHandsReady;
  }
  switch (ps.weapon_state) {
    case kRtcwSpHandsDropping:
    case kRtcwSpHandsDroppingToReload:
      h.finish_change();
      return;
    case kRtcwSpHandsRaising:
      ps.weapon_state = kRtcwSpHandsReady;
      h.start(kRtcwHandsIdle1);
      return;
    case kRtcwSpHandsRaisingToReload:
      ps.weapon_state = kRtcwSpHandsReady;
      h.begin_reload(ps.weapon);
      return;
    default:
      break;
  }
  if (worn != nullptr) {
    rtcw_worn_trigger(ps, keep, m, rules, anim, *worn);
    return;
  }
  if (ps.weapon == 0 || h.charging()) return;

  // The trigger. (The second attack button is read from the first one's bit.)
  if ((m.cmd.buttons & kRtcwButtonAttack) == 0 && !delayed) {
    ps.weapon_time = 0;
    ps.weapon_delay = 0;
    if (firing) h.carry_on(kRtcwHandsIdle1);
    ps.weapon_state = kRtcwSpHandsReady;
    return;
  }
  if (h.held_back(water_level)) return;
  h.fire(delayed, right_turn);
}

void rtcw_aim_spread_sp(RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m) {
  if ((ps.entity_flags & kEfZooming) != 0) {  // a zoom is never steady
    ps.aim_spread = 255;
    keep.aim_spread_float = 255;
    return;
  }
  const auto turn = [](int32_t a) { return double(a) * (360.0 / 65536); };
  const float command_s = float(double(m.cmd.server_time - m.old_cmd.server_time) / 1000.0);
  float steady = handling(ps.weapon).steady;
  float grow = 0, settle = kSettles;
  if (steady != 0) {
    if ((ps.entity_flags & kEfCrouching) != 0 && ps.ground_entity != kNoGround)
      steady = float(double(steady) * 0.5);  // steadier crouched on the ground
    settle = command_s * kSettles / steady;
    float moved = 0;
    for (int i = 0; i < 2; ++i)
      moved = float(double(moved) + std::abs(turn(m.cmd.angles[i]) - turn(m.old_cmd.angles[i])));
    for (int i = 0; i < 2; ++i) {
      if (scoped(ps.weapon))
        moved = float(double(moved) + std::abs(double(ps.velocity[i])));
      else if (ps.weapon == kRtcwWeaponPanzerfaust)
        moved = float(double(moved) + double(0.01f) * std::abs(double(ps.velocity[i])));
    }
    float rate = moved / command_s;  // degrees (and units) a second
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

int32_t rtcw_gap_after_shot_sp(int32_t weapon) { return gap_after_shot(weapon, 0); }

int32_t rtcw_held_aim_spread_sp(int32_t weapon) {
  constexpr double kSecondMs = 1000;
  const Handling h = handling(weapon);
  if (h.steady == 0) return 0;
  const double kick = h.kick + (h.random_kick ? (kKickDice - 1) / 2.0 : 0);
  const double settled = gap_after_shot(weapon, 0) / kSecondMs * double(kSettles / h.steady);
  return kKickSpreads * kick > settled ? 255 : 0;
}

int32_t rtcw_left_to_fire_sp(const RtcwPlayerState& ps, bool no_weapon_clips) {
  const int32_t w = ps.weapon;
  if (no_weapon_clips) return ps.ammo[ammo_slot(w)];
  int32_t slot = clip_slot(w);
  if (w == kRtcwWeaponAkimbo &&
      !right_hand_turn(w, ps.ammo_clip[kRtcwWeaponAkimbo], ps.ammo_clip[kRtcwWeaponColt]))
    slot = kRtcwWeaponColt;
  return ps.ammo_clip[slot];
}

}  // namespace ge::classic
