// OUR OWN WEAPONS, ARMOUR, AMMUNITION AND HEALTH IN QUAKE II'S RULES (classic remix's
// `cr_items se`, the `sv_wear se` the rules wear). The numbers are ours, the same in every game
// (classic/own_arsenal.hpp); the places are Quake II's, so any client can join and one of ours
// draws ours in them (classic/own_weapons.hpp, own_items.hpp).
//
// Unlike another game's arsenal (q2_quake_arms.hpp, q2_arena_arms.hpp), ours add no weapons: each
// keeps the game's row in `kSqWeapons`, its item, its key and its ammunition, and only what a shot
// does, what it costs and how soon the next one comes change.
//
// - **The weapons** (`sq_own_arm`): one of ours in every place of the game's own eleven
//   (classic/own_arsenal.hpp `kOwnInQ2`); the mission packs' stay theirs. The hand steps ten times
//   a second, so our clock is the length of its fire run and the ready frame (`sq_worn_runs`); a
//   gun that fires as it is held goes round the game's own run, a shot a step, which is our clock
//   for all three. A shot takes our cost (`sq_own_cost`): the minigun's two rounds, the room
//   clearer's forty cells.
// - **The items** (`sq_own_pick_up`): the jacket, the combat and the body armour are our light,
//   medium and heavy, all of them and the shards onto one count at one share of a blow; the four
//   health items are the stim, the small, the medium and the mega health; every kind of ammunition
//   comes by our box and is carried to our most; one of our weapons lies with our own rounds.
//   Grenades are the hand's and the launcher's both, as in the game: our bombs.
//
// ge:summary Our own weapons, armour, ammunition and health in Quake II's places and rules
// ge:keywords cr_items se sv_wear own-arms sq_own_arm sq_own_pick_up sq_worn_runs own-arsenal q2
// ge:keywords real-weapons remix-weapons
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q2_own_arms_test.cpp
#pragma once

#include <cmath>
#include <iterator>
#include <optional>

#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/q2/defs/q2_weapon_table.hpp"
#include "shooters_edge/q2/server/q2_lent_arms.hpp"

namespace shooters_edge::server {

struct SqBody;

// The one of ours in the place of weapon `w`; null for one that stays the game's (a pack's).
constexpr const gc::OwnArm* sq_own_arm(int w) {
  if (w < 0 || w >= static_cast<int>(std::size(gc::kOwnInQ2))) return nullptr;
  return gc::own_arm(gc::kOwnInQ2[w]);
}
static_assert(static_cast<int>(SqWeapon::blaster) == 0 &&
              static_cast<int>(SqWeapon::hand_grenade) + 1 ==
                  static_cast<int>(std::size(gc::kOwnInQ2)));

// The rounds a shot of weapon `w` takes, `ours` worn or not.
constexpr int sq_own_cost(int w, bool ours) {
  const gc::OwnArm* a = ours ? sq_own_arm(w) : nullptr;
  return a != nullptr ? a->cost : kSqWeapons[w].per_shot;
}

// THE FLASH AND THE SOUND OF A SHOT of weapon `w` (its muzzle flash's number on the wire, -1 none,
// and the file heard), `ours` worn or not: our pistol, in the blaster's place, is one round of the
// machine gun's, and a gun of ours shows all the rounds its row fires at once.
struct SqShotReport {
  int flash = -1;
  const char* sample = nullptr;
};
SqShotReport sq_shot_report(int w, int shots, bool ours);

// The effect bits our plasma rifle's ball flies with: the plasma's and the hyperblaster's together,
// which no shot of the game's own has, so a client of ours knows it (client/q2_missile.cpp) and
// any other lights it as a glowing bolt.
inline constexpr int kSqOwnPlasmaEffects = 0x01000000 | 64;

// How far a blast of ours reaches.
constexpr float sq_own_blast_reach(const gc::OwnArm& a) { return a.splash > 0 ? a.splash + 40 : 0; }

// Weapon `w`'s runs of frames: the game's, or (`ours` worn) with a fire run as long as our clock:
// the hand stands one frame ready between two runs, so the run is a frame shorter than the clock. A
// gun that fires as it is held and the grenade in the hand keep the game's runs. A `lent` weapon's
// is its own (q2_lent_arms.hpp).
inline gc::Q2ArmFrames sq_worn_runs(int w, bool ours, const SqLent* lent = nullptr) {
  gc::Q2ArmFrames f = sq_runs(kSqWeapons[w]);
  if (const SqLentArm* l = sq_lent_arm(lent, w)) f.last_fire = f.last_activate + l->run;
  const bool once = sq_held_fire(w) == gc::Q2Held::once && w != int(SqWeapon::hand_grenade);
  if (const gc::OwnArm* a = ours && once ? sq_own_arm(w) : nullptr)
    f.last_fire = f.last_activate + static_cast<int>(std::lround(a->refire_s * 10)) - 1;
  return f;
}

// Our ammunition in each of the game's kinds.
struct SqOwnRounds {
  SqAmmo theirs;
  gc::OwnAmmoKind ours;
};
inline constexpr SqOwnRounds kSqOwnRounds[] = {
    {SqAmmo::shells, gc::OwnAmmoKind::shells},   {SqAmmo::rockets, gc::OwnAmmoKind::rockets},
    {SqAmmo::bullets, gc::OwnAmmoKind::bullets}, {SqAmmo::cells, gc::OwnAmmoKind::cells},
    {SqAmmo::slugs, gc::OwnAmmoKind::slugs},     {SqAmmo::grenades, gc::OwnAmmoKind::bombs},
};
// A new body's carry limits, ours worn.
void sq_own_body(SqBody& body);
// Item `item` taken by our rule: true taken, false refused, nothing when it is none of ours.
// `count`: a map's own count of an ammunition box (0 none).
std::optional<bool> sq_own_pick_up(int item, SqBody& body, int count);

}  // namespace shooters_edge::server
