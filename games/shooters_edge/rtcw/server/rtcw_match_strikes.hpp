// THE LIEUTENANT'S CALLS IN A MULTIPLAYER MATCH of Return to Castle Wolfenstein: bombs from an
// aeroplane where the marker smoke lies, and artillery where the binoculars look.
//
// - **The smoke** is thrown as a grenade is, for the whole charge bar (half of it is enough to
//   throw). Four seconds later the pilot answers: with open sky above, ten bombs fall in a row
//   across the way it was thrown, one after another from a second later on.
// - **Artillery** is called with the trigger while the binoculars are up, for a full charge bar.
//   A spotter's round marks the place after five seconds with trails of its side's smoke; four
//   rounds follow, two seconds apart, each somewhere about it.
// - Either is refused with no open sky above the place. Only the caller hears the answer.
//
// ge:summary Return to Castle Wolfenstein's airstrike and artillery: calls, answers, falling rounds
// ge:keywords rtcw match lieutenant airstrike smoke-grenade artillery binoculars spotter-round
// ge:skill shooter
// ge:test tests/rtcw_match_strikes_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwMissileInAir;

// The trigger pulled by `slot` with the binoculars up: a call, if it may make one. False when they
// are not.
bool rtcw_match_call_artillery(RtcwGameRules& r, int32_t slot);
// The smoke `m` calls the aeroplane; it burns on until the last bomb.
void rtcw_match_call_bombs(RtcwGameRules& r, RtcwMissileInAir& m);
// Each frame: the rounds on their way.
void rtcw_match_strikes_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
