// THE MEDIC'S SYRINGE AND THE ENGINEER'S PLIERS IN A MULTIPLAYER MATCH of Return to Castle
// Wolfenstein.
//
// - **The syringe** brings back a teammate who lies dead within reach, where they lie, with half
//   their health and all they carried; one with no room to stand comes back crouched. A syringe
//   that found nobody is not used up.
// - **The pliers** arm dynamite of their own side that lies unarmed, and defuse any that is armed.
//   Either takes a few seconds of work. Armed, it bursts half a minute later; armed near an
//   objective of the other side, or the enemy's defused near one, it is news to everyone
//   (rtcw_match_grounds.hpp).
//
// Not yet: the pliers mending a broken mounted gun, until a match has those.
//
// ge:summary Return to Castle Wolfenstein's medic syringe and engineer pliers: revive, arm, defuse
// ge:keywords rtcw match medic-syringe revive engineer pliers arm-dynamite defuse class-weapon
// ge:skill shooter
// ge:test tests/rtcw_match_tools_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::server {

struct RtcwGameRules;

// The tool in the hands of `slot` used once; false when that is no tool.
bool rtcw_match_use_tool(RtcwGameRules& r, int32_t slot);

}  // namespace shooters_edge::server
