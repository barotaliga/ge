// The tester's footwork: what he hangs on, jumps up onto and leaps over, and the edge he stops at.
//
// Each looks at where he stands and how he moves now, once a command. Those that jump turn `dir`,
// the way he is to move, and say whether he jumps with this command.
//
// ge:summary The tester's footwork: ladders, jumps up, leaps over gaps, the edge of a deep fall
// ge:keywords rtcw tester ladder jump leap gap edge deep-fall run-up foothold
// ge:skill shooter bots
// ge:test tests/rtcw_tester_course_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace shooters_edge::server {

inline constexpr float kRtcwLeapDeep = 64;  // a leap so far down needs no run
inline constexpr float kRtcwBrake = 0.25f;  // of his speed, that he steers against

// The way into the face of a ladder he hangs on; no way at all when there is none.
sh::Vec3f rtcw_tester_ladder(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot);

// Up onto something, `dir` the way he then moves: he slows first, or he is carried past it, but
// what lies further off he goes at with a little speed. True when he jumps now; a key still held
// from the last jump gives no other.
bool rtcw_tester_springs(const RtcwGameRules& r, int32_t slot, sh::Vec3f to, sh::Vec3f& dir);

// Whether a step along `dir`, or on the way he already moves, takes him over a fall that hurts.
bool rtcw_tester_deep_ahead(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot,
                            sh::Vec3f dir, const RtcwWayPoint* next);

// Over the gap before him to `next`, `dir` the way he then moves: back for a run unless he already
// has one straight at it, then on in a line and off the edge. True when he jumps now.
bool rtcw_tester_leaps(const RtcwGameRules& r, RtcwTester& t, int32_t slot,
                       const RtcwWayPoint& next, sh::Vec3f& dir);

// Whether a place on his way just before him hurts now or did a moment ago (a blade that swings
// through it, a press that comes down on it), and he is not in it yet: he waits till it is still.
bool rtcw_tester_holds_back(const RtcwGameRules& r, RtcwTester& t, sh::Vec3f here);

}  // namespace shooters_edge::server
