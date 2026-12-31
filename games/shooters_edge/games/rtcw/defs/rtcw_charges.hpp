// Return to Castle Wolfenstein's thrown and rocket charges in single player: how a grenade, a
// pineapple or a stick of dynamite leaves the hand, how a panzerfaust's rocket flies, how long each
// burns, how far and hard it bursts, and how it bounces.
//
// THE THROW follows the pitch: level it goes at half the charge's best speed, 50 degrees up at all
// of it, 40 degrees down and lower at a tenth. Looking down it is tossed underhand: level, from
// lower and further ahead, a little harder. Any other throw is raised a little above the view.
//
// THE BLAST falls off evenly from the middle to nothing at its reach. The player's own thrown
// charges hold double; a character's rocket is slower and weaker than the player's.
//
// ge:summary Return to Castle Wolfenstein's grenades, dynamite and rockets in numbers: the throw,
// ge:summary the fuse, the blast, the bounce
// ge:keywords rtcw grenade pineapple dynamite panzerfaust rocket throw fuse blast splash radius
// ge:keywords bounce underhand
// ge:skill shooter classic
// ge:test tests/rtcw_missiles_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace ge::classic {

struct RtcwCharge {
  std::string_view name;  // what scripts call it
  int32_t weapon = kRtcwWeaponNone;
  bool thrown = true;   // else it flies straight and bursts on what it meets
  bool laid = false;    // dynamite: heavy, it lies where it lands
  bool inert = false;   // a nail or a bolt: nothing bursts, and it marks as a round does
  bool touchy = false;  // thrown, but it bursts on a body it meets
  int32_t blast = 0;    // at its middle, and what a rocket does to the one it strikes
  float reach = 0;      // the blast's
  float fades = 0;      // points of it each unit from the middle takes (0: evenly down to nothing)
  float speed = 0;      // a rocket's; a multiplayer throw's hardest (single player's is
                        // rtcw_missile_path.hpp's)
  float aside = 0;      // multiplayer: how far right of the eye it starts
  int32_t burst_death = kRtcwDeathUnknown;   // `RtcwDeath` of the blast
  int32_t strike_death = kRtcwDeathUnknown;  // of a rocket's strike
  // Another game's great ball (rtcw_worn_arms.hpp): on its way it hurts everyone it sees this near
  // ten times a second, and as it bursts everyone this near whom its shooter sees as well, the
  // nearer the more.
  int32_t rays = 0, sweeps = 0;
  float rays_reach = 0, sweeps_reach = 0;
};

// The charge's row; null for a weapon that throws or launches none.
const RtcwCharge* rtcw_sp_charge(int32_t weapon);

// A charge as one shooter sends it: its numbers after the player's doubling or the character's own
// rocket.
struct RtcwLoad {
  int32_t strike = 0, blast = 0;
  float reach = 0, speed = 0;
};
RtcwLoad rtcw_sp_load(const RtcwCharge& charge, bool by_cast);

// How long it burns on, thrown with `held_ms` left on the fuse in the hand (0: it was not lit
// there). Dynamite is set in whole steps of five seconds.
int32_t rtcw_sp_fuse(const RtcwCharge& charge, int32_t held_ms);

// What the blast does `away` from its middle: 0 outside its reach
// (`fades` as a charge has it).
int32_t rtcw_blast_at(int32_t blast, float reach, float away, float fades = 0);
// A blast a body could leap on: the grenades' and rockets'.
bool rtcw_sp_leaps(int32_t cause);
// Of such an explosive's `damage`, what the player takes at this skill (0 easiest); other causes
// whole.
int32_t rtcw_sp_eased(int32_t damage, int32_t cause, int32_t skill);
// The way a scorch faces: back along the flight, leaning to the surface until it surely meets it.
ge::shooter::Vec3f rtcw_scorch_way(ge::shooter::Vec3f flight, ge::shooter::Vec3f normal);

}  // namespace ge::classic
