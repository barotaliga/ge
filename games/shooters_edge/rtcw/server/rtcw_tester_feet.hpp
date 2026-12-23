// The tester's footwork: the shared feet's keys (kits/shooterbots/way_feet.hpp) fitted to how this
// game's player moves, the edge he stops at and what hurts before him.
//
// What this game asks of a player beyond the shared feet: he takes hold of a ladder only when he
// looks at its rungs, his next jump goes only `jump_wait_ms` after the last, and in the water the
// way he looks is the way he swims, so while he looks elsewhere he rises and dives by the jump and
// crouch keys.
//
// ge:summary The tester's footwork: the shared feet's keys fitted to the game's move, edges, blades
// ge:keywords rtcw tester ladder jump leap gap edge deep-fall way_feet way_keys foothold
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_course_test.cpp
#pragma once

#include <cstdint>
#include <span>

#include "shooterbots/way_feet.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace shooters_edge::server {

// What the feet come to in this game: the way he moves, its length the share of his full speed,
// the view it wants, and the jump (over 0) and crouch (under 0) keys.
struct RtcwTesterStride {
  sh::Vec3f dir, want;
  int8_t up = 0;
  bool sprints = false;
};
// His next stride along the way he is on.
RtcwTesterStride rtcw_tester_strides(const RtcwGameRules& r, RtcwTester& t, int32_t slot);

// The way into the face of a ladder he hangs on; no way at all when there is none.
sh::Vec3f rtcw_tester_ladder(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot);

// Whether a step along `dir`, or on the way he already moves, takes him over a fall that hurts;
// `next` the place he goes to, when there is one.
bool rtcw_tester_deep_ahead(const RtcwGameRules& r, const gc::RtcwPlayerState& ps, int32_t slot,
                            sh::Vec3f dir, const sh::Vec3f* next);

// Whether a place on his way just before him hurts now or did a moment ago (a blade that swings
// through it, a press that comes down on it), and he is not in it yet: he waits till it is still.
bool rtcw_tester_holds_back(const RtcwGameRules& r, RtcwTester& t, sh::Vec3f here);

}  // namespace shooters_edge::server
