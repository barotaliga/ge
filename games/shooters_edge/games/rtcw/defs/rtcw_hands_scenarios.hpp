// THE RECORDED SCENARIOS OF RETURN TO CASTLE WOLFENSTEIN'S WEAPON IN THE HANDS (rtcw_hands.hpp),
// the weapon step alone, with no world: every weapon raised, fired held and tapped, reloaded and
// emptied; the two pistols; grenades and dynamite held on their fuses (in the campaign and in
// another game type); firing under water, leaning, zoomed; the rotary gun spun up and overheated;
// the holdable items; the server with no clips; the cast's own weapons; the dead, spectators,
// the newly spawned and a mounted gun; the aim's spread while turning and running scoped; haste;
// and seeded random commands (buttons, weapons, reloads, frame times, turns) over all of it.
//
// A recording is text: every `every`th command of a scenario and its last write one line of the
// weapon's fields in hex, with a hash folded over EVERY command's whole state and keep since the
// scenario began. The stepper is a parameter, which is how the step is held to a reference.
//
// ge:summary Return to Castle Wolfenstein's weapon step's recorded scenarios and their recording
// ge:keywords rtcw hands weapon-step scenarios recording stepper golden rtcw_hands_recording
// ge:skill classic shooter testing
// ge:test tests/rtcw_hands_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace ge::classic {

// What steps the hands. `step` runs one step `msec` long in water `water_level` deep (the
// command's time less the state's), then `spread` the aim's spread after it.
struct RtcwHandsStepper {
  void* ctx = nullptr;
  void (*step)(void* ctx, RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
               const RtcwMoveRules& rules, int32_t msec, int32_t water_level) = nullptr;
  void (*spread)(void* ctx, RtcwPlayerState& ps, RtcwMoveKeep& keep, const RtcwMove& m,
                 const RtcwMoveRules& rules) = nullptr;
};

// Every single player scenario run through `stepper` (both calls set), as lines.
std::vector<std::string> rtcw_hands_recording(RtcwHandsStepper stepper, int every = 4);
// Every multiplayer scenario: the same kinds, multiplayer's weapons (the class weapons, the
// tools, the second dynamite), the player's automatic reload on and off, the class charges, the
// mounted gun, tapped pistols, the zoomed marker, in a team game and the campaign's game type.
std::vector<std::string> rtcw_hands_recording_mp(RtcwHandsStepper stepper, int every = 4);

}  // namespace ge::classic
