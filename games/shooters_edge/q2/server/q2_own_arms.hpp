// OUR OWN WEAPONS, ARMOUR, AMMUNITION AND HEALTH IN QUAKE II'S RULES (classic remix's
// `cr_items se`, the `sv_wear se` the rules wear). The numbers are ours, the same in every game
// (classic/own_arsenal.hpp); the places are Quake II's, so any client can join and one of ours
// draws ours in them (classic/own_weapons.hpp, own_items.hpp).
//
// Unlike another game's arsenal (q2_quake_arms.hpp, q2_arena_arms.hpp), ours take four of Quake
// II's weapons and leave the rest its own: each weapon keeps its row in `kSqWeapons`, its item,
// its key and its ammunition, and only what a shot does and how soon the next one comes change.
//
// - **The weapons** (`sq_own_arm`): the shotgun, the double shotgun (the super shotgun's), the
//   grenade launcher and the rocket launcher. The blaster and the rest are the game's. The hand
//   steps ten times a second, so our clock is the length of its fire run and the ready frame
//   (`sq_worn_runs`).
// - **The items** (`sq_own_pick_up`): the jacket, the combat and the body armour are our light,
//   medium and heavy, all of them and the shards onto one count at one share of a blow; the four
//   health items are the stim, the small, the medium and the mega health; shells and rockets come
//   by our box and are carried to our most; one of our weapons lies with our own rounds. Grenades
//   are also the game's hand grenade, so their box and their most stay its own, and the grenade
//   launcher goes on firing them.
//
// ge:summary Our own weapons, armour, ammunition and health in Quake II's places and rules
// ge:keywords cr_items se sv_wear own-arms sq_own_arm sq_own_pick_up sq_worn_runs own-arsenal q2
// ge:keywords real-weapons remix-weapons
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q2_own_arms_test.cpp
#pragma once

#include <cmath>
#include <optional>

#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/q2/defs/q2_weapon_table.hpp"
#include "shooters_edge/q2/server/q2_lent_arms.hpp"

namespace shooters_edge::server {

struct SqBody;

// The one of ours in the place of weapon `w`; null for one that stays the game's.
constexpr const gc::OwnArm* sq_own_arm(int w) {
  switch (static_cast<SqWeapon>(w)) {
    case SqWeapon::shotgun:
      return gc::own_arm("shotgun");
    case SqWeapon::super_shotgun:
      return gc::own_arm("double_shotgun");
    case SqWeapon::grenade_launcher:
      return gc::own_arm("grenade_launcher");
    case SqWeapon::rocket_launcher:
      return gc::own_arm("rocket_launcher");
    default:
      return nullptr;
  }
}

// How far a blast of ours reaches.
constexpr float sq_own_blast_reach(const gc::OwnArm& a) { return a.splash + 40; }

// Weapon `w`'s runs of frames: the game's, or (`ours` worn) with a fire run as long as our clock:
// the hand stands one frame ready between two runs, so the run is a frame shorter than the clock.
// A `lent` weapon's is its own (q2_lent_arms.hpp).
inline gc::Q2ArmFrames sq_worn_runs(int w, bool ours, const SqLent* lent = nullptr) {
  gc::Q2ArmFrames f = sq_runs(kSqWeapons[w]);
  if (const SqLentArm* l = sq_lent_arm(lent, w)) f.last_fire = f.last_activate + l->run;
  if (const gc::OwnArm* a = ours ? sq_own_arm(w) : nullptr)
    f.last_fire = f.last_activate + static_cast<int>(std::lround(a->refire_s * 10)) - 1;
  return f;
}

// A new body's carry limits, ours worn.
void sq_own_body(SqBody& body);
// Item `item` taken by our rule: true taken, false refused, nothing when it is none of ours.
// `count`: a map's own count of an ammunition box (0 none).
std::optional<bool> sq_own_pick_up(int item, SqBody& body, int count);

}  // namespace shooters_edge::server
