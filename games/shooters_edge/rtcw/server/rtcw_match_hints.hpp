// WHAT THE PLAYER IS TOLD HE LOOKS AT in a match of Return to Castle Wolfenstein
// (`rtcw_match_hints_look`; the campaign's is rtcw_game_hints.hpp).
//
// - Looked up ten times a second along the line of sight, past the boxes round objectives and past
//   triggers; past people too, but for a medic, who is told of a teammate to be revived.
// - Each class is told only what it can do: an engineer of dynamite to disarm and guns to mend (the
//   number beside the hint is how far the work has come), a soldier of every weapon on the ground,
//   a lieutenant of the submachine guns, others of none.
// - What only dynamite breaks is said to those who may break it, while they stand in the ground the
//   other side holds; to anyone else nothing at all is said (`kForcedNone`, so that the client does
//   not say it of its own accord).
//
// ge:summary Return to Castle Wolfenstein's cursor hints in a match: what is looked at, by class
// ge:keywords rtcw match cursor-hint revive disarm build dynamite objective-ground engineer medic
// ge:keywords rtcw_match_hints_look
// ge:skill shooter
// ge:test tests/rtcw_match_hints_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::server {

struct RtcwGameRules;

// The hint of the player in `slot` looked up anew once it is due.
void rtcw_match_hints_look(RtcwGameRules& r, int32_t slot);

}  // namespace shooters_edge::server
