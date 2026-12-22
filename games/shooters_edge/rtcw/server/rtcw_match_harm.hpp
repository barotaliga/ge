// HARM AND DEATH IN A MULTIPLAYER MATCH of Return to Castle Wolfenstein.
//
// - A blow drives the body, then takes its health: nothing from a teammate with friendly fire off,
//   nothing from a body just given; a head struck doubles it, with fifty at the least, and the
//   first takes the hat.
// - The fallen lie where they are and cry for a medic. They wait for the wave once they jump, or
//   at once when little of them is left; one hurt further comes apart.
// - A kill is a point for the killer and its side; a teammate's costs three.
//
// ge:summary Return to Castle Wolfenstein's multiplayer harm: friendly fire, headshots, death
// ge:keywords rtcw match harm damage death friendly-fire headshot gib medic-cry score frag
// ge:keywords rtcw_match_harm rtcw_match_down
// ge:skill shooter
// ge:test tests/rtcw_match_fight_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kRtcwMpEventSound = 67, kRtcwMpEventObituary = 85;

// The blow struck (its causes are multiplayer's): how much health it took.
int32_t rtcw_match_harm(RtcwGameRules& r, const RtcwBlow& blow);
// The player dead, whoever's work `blow` was.
void rtcw_match_die(RtcwGameRules& r, const RtcwBlow& blow);
// `points` to the player and its side.
void rtcw_match_score(RtcwGameRules& r, int32_t slot, int32_t points);
// One lying dead: off to wait when it asks to (`up`: it holds jump) or nothing is left of it.
void rtcw_match_down(RtcwGameRules& r, int32_t slot, bool up);

}  // namespace shooters_edge::server
