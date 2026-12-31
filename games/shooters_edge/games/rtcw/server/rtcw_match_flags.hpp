// The flags on their poles of a multiplayer map, and the fields an objective is carried into.
//
// A FLAG (`team_WOLF_checkpoint`) is nobody's until a player walks into its pole; from then on the
// other side takes it the same way. It moves for a second, and nobody takes it meanwhile. Its
// script is told `axis_capture` or `allied_capture`; whoever took it scores, more when it was the
// enemy's.
// - One that moves a side's place to appear at (spawnflag 1) turns the places it targets over to
// its
//   new side (rtcw_match_spots.hpp), and may be flown by one side alone (spawnflag 4 the Axis, 8
//   the Allies): the other only pulls it down.
// - In the capture-and-hold mode every other flag counts, each five seconds, for the side it flies.
// - A kill near a flag its side holds is worth more: 3 points, 1 for a place to appear at.
// - One with spawnflag 2 is taken with the use key: nobody's, at the first press; the other side's,
//   by a press for each of its ten holds and one more. Two seconds without a press and it is all
//   the holder's again. Whoever presses reads how much is left.
//
// A FIELD (`trigger_flagonly`) waits for whoever carries the objective of the side its spawnflags
// name (1 the Axis', 2 the Allies'): it scores its `score` (20), its script hears `death`, and it
// is gone.
//
// ge:summary Return to Castle Wolfenstein's checkpoint flags and the fields objectives are taken to
// ge:keywords rtcw match checkpoint flag trigger_flagonly capture spawn-point
// ge:skill shooter
// ge:test tests/rtcw_match_flags_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/server/rtcw_spawn.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;

// The entity spawned as a flag; false when it is none.
bool rtcw_flag_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// The player in `slot` walked into `entity`; nothing when it is no flag.
void rtcw_flag_touched(RtcwGameRules& r, int32_t entity, int32_t slot);
// The player in `slot` pressed the use key at `entity`; false when it is no flag.
bool rtcw_flag_used(RtcwGameRules& r, int32_t entity, int32_t slot);
// The player in `slot` stands in `entity`; false when it is no field.
bool rtcw_flag_field_touched(RtcwGameRules& r, int32_t entity, int32_t slot);
// `killer` killed `victim`, of the other side: its points when a flag of its own stood near.
void rtcw_flags_guarded(RtcwGameRules& r, int32_t victim, int32_t killer);
void rtcw_flags_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
