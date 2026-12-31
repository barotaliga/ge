// ANOTHER GAME'S WEAPONS IN THIS GAME'S HANDS (classic remix, the server's `sv_wear`): what a
// player holds keeps its name, its model and its ammunition, and fires as Quake's, Quake II's or
// Quake III Arena's weapon does, by that game's own numbers.
//
// WHICH WEAPON STANDS FOR WHICH goes by the part it plays, so both releases' numbers share a row:
//
//   in the hands               q1                 q2                 q3
//   a knife                    axe                blaster            gauntlet
//   a pistol                   shotgun            shotgun            machinegun
//   a submachine gun           super shotgun      machinegun         machinegun
//   a rifle, with a scope or   nailgun            railgun            railgun
//   none
//   the FG 42                  nailgun            super shotgun      shotgun
//   the venom gun              super nailgun      chaingun           plasma gun
//   a grenade                  grenade launcher   grenade launcher   grenade launcher
//   the panzerfaust            rocket launcher    rocket launcher    rocket launcher
//   the flamethrower           lightning gun      hyperblaster       lightning gun
//   the tesla gun              lightning gun      BFG10K             BFG10K
//
// Everything else (dynamite, the tools, the packs) stays what it is.
//
// - **The clock** is the worn weapon's: its time between shots and its rounds a shot, taken from
//   the clip and then from what is carried, so nothing is reloaded, heats up or waits for a charge.
// - **The numbers** are a match's in multiplayer and single player's in the campaign where that
//   game has two sets.
// - **A held trigger of Quake II's** (`run`) goes through that game's own fire run, a step a tenth
//   of a second: the chaingun spins up from one bullet a step to three, and down again.
// - **The wait** (`waits_ms`) from the press to what it does: Quake's axe lands 0.2 s after it is
//   swung, Quake II's BFG10K lets its ball go 0.8 s after the trigger.
// - **A change** (`up_ms`, `down_ms`) takes Quake II's weapons as long as their own hand's frames.
//
// ge:summary Quake's, Quake II's and Quake III Arena's weapons fired from this game's, as rows
// ge:keywords rtcw classic-remix sv_wear cr_items worn-arms rtcwworn rtcw_worn_arm nailgun railgun
// ge:keywords super-shotgun lightning-gun gauntlet hyperblaster chaingun bfg bfg10k
// ge:skill classic shooter
// ge:test tests/rtcw_worn_arms_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace ge::classic {

enum class RtcwWornShot : uint8_t {
  kCut,    // a blade at arm's length
  kLines,  // rounds, pellets, a rail or a beam: they strike at once
  kSent,   // a nail, a bolt, a grenade, a rocket: it flies
};

// Whose weapon it is: its shot is fired by that game's own code (rtcw_worn_shots.hpp).
enum class RtcwWornOf : uint8_t { kNone, kQuake, kQuake2, kQuake3 };

struct RtcwWornArm {
  std::string_view name;
  RtcwWornOf of = RtcwWornOf::kNone;
  int32_t number = 0;  // its own there: a `Q1ArmId`, a `Q2ArmId` or Quake III Arena's weapon number
  RtcwWornShot shot = RtcwWornShot::kLines;
  int32_t gap_ms = 0;    // between shots
  int32_t cost = 0;      // rounds a shot
  int32_t waits_ms = 0;  // from the press until it strikes or leaves
  int32_t run = -1;      // Quake II's weapon (`Q2ArmId`) whose held fire run says the shots, one
                         // round each (`lines` and `cost` are then those at full speed); -1: none
  int32_t up_ms = 0, down_ms = 0;  // taken up and put away in this long; 0: as this game's own
  int32_t damage = 0;              // of a cut or of each line
  // What a player who weighs his weapons goes by (rtcw_worn_choice.hpp); the shot itself is the
  // game's own. Lines: how many, how far each strays at its most (a share of the way forward), and
  // how far the two halves of them are turned apart, degrees either way.
  int32_t lines = 1;
  float across = 0, up = 0, apart = 0;
  float reach = 0;     // of a cut or a line
  int32_t let_go = 0;  // fired in the water: what every round left does at once
  // What it sends: the numbers the missiles go by (rtcw_charges.hpp), and here how it leaves.
  RtcwCharge charge;
  int32_t strike = 0;    // what it does to the one it meets
  int32_t luck = 0;      // its strike does up to this much more
  float lift = 0;        // thrown this fast upwards as well
  float loft = 0;        // or aimed this much higher (a share of the way forward)
  float scatter = 0;     // and this far off either way, units a second
  int32_t burns_ms = 0;  // gone or burst after this
};

// Another game's weapons as a whole, or null: the game's own. `id` is what `sv_wear` holds.
struct RtcwWorn;
const RtcwWorn* rtcw_worn(std::string_view id, RtcwRelease release);
std::string_view rtcw_worn_id(const RtcwWorn& worn);
// What `weapon` of the release's own numbers fires as; null: as itself.
const RtcwWornArm* rtcw_worn_arm(const RtcwWorn* worn, int32_t weapon);

// A missile such a weapon sent carries this in its entity's `damage_flags`, a word no other missile
// uses: whoever draws it tells it from this game's own of the same weapon.
inline constexpr int32_t kRtcwWornMissile = 1;

// A save names what a missile in the air was sent by with one number, above every weapon's.
inline constexpr int32_t kRtcwWornCharges = 1000;
// 0 for a charge that is none of the campaign's worn ones; null for a number that names none.
int32_t rtcw_worn_charge_number(const RtcwCharge* charge);
const RtcwCharge* rtcw_worn_charge(int32_t number);

}  // namespace ge::classic
