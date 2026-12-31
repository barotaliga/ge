// RETURN TO CASTLE WOLFENSTEIN'S FOUR CLASSES, AND WHAT EACH ONE CARRIES INTO A MULTIPLAYER MATCH.
//
// A player is a soldier, a medic, an engineer or a lieutenant. Everyone has a knife and their
// side's pistol and grenade; then:
//
//   soldier     4 grenades and the gun asked for: a machine pistol with two spare magazines, or one
//               of the heavy guns nobody else may choose
//   medic       1 grenade, their side's machine pistol with no spare, ten syringes, health packs
//   engineer    8 grenades, their side's machine pistol with 32 spare rounds, dynamite, pliers
//   lieutenant  1 grenade, any of the machine pistols with one spare magazine, binoculars,
//               ammunition packs, the marker smoke and the call for artillery
//
// `RtcwMpGun` is the number a client asks for its gun by; one that names none, or one its class may
// not carry, gives the side's own machine pistol. In a knives only match the guns and the
// lieutenant's things stay at home, and a medic has twenty syringes.
//
// Each medic of a side raises what every fresh body of that side starts with (`rtcw_mp_health`).
//
// ge:summary Return to Castle Wolfenstein's multiplayer classes: what each carries, starting health
// ge:keywords rtcw rtcw-classes soldier medic engineer lieutenant loadout spawn-weapon outfit
// ge:keywords class-weapon multiplayer knife-only starting-health rtcw_mp_outfit
// ge:skill classic shooter
// ge:test tests/rtcw_mp_classes_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace ge::classic {

enum RtcwMpClass : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kRtcwMpSoldier = 0,
  kRtcwMpMedic,
  kRtcwMpEngineer,
  kRtcwMpLieutenant,
};

enum RtcwMpGun : int32_t {  // NOLINT(performance-enum-size): a number a client sends
  kRtcwMpGunMp40 = 3,
  kRtcwMpGunThompson = 4,
  kRtcwMpGunSten = 5,
  kRtcwMpGunMauser = 6,  // with its scope
  kRtcwMpGunPanzerfaust = 8,
  kRtcwMpGunVenom = 9,
  kRtcwMpGunFlamethrower = 10,
};

struct RtcwMpOutfit {
  int32_t play_as = kRtcwMpSoldier;
  int32_t gun = 0;
  bool axis = true;
  bool knives_only = false;
};

// Puts what `want` says into the hands of `ps`, taking whatever it held; its class where the client
// reads it, and its class weapon ready. A gun its class may not have is replaced in `want` too.
void rtcw_mp_outfit(RtcwPlayerState& ps, RtcwMpOutfit& want);

// The health a fresh body starts with, and may be healed to, with `medics` on its side.
int32_t rtcw_mp_health(int32_t medics);

}  // namespace ge::classic
