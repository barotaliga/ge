// THE CAMPAIGN'S LEVEL AS THE SHARED WAY SEARCH READS IT (kits/shooterbots/way.hpp), for the tester
// (rtcw_tester.hpp). The characters' bot maps end at
// what no character passes; the search feels out every way the player's own body has.
//
// - **The body** (`rtcw_way_body`): the player's box, his run and his jump, how a ladder and water
//   take him, and what a fall costs him in this game.
// - **What gives way** is left out of the sweeps and is a zone instead (`open`): a door his hand
//   opens, and what a shot breaks. A door that stands open is a wall where it stands; one locked
//   for good, or to a switch away from it, is one too, and a `bar` when it is asked what shuts a
//   place off. Bodies are left out: they move.
// - **What does harm** is a `risk`: a field that takes much at a touch is never gone through while
//   it is on, and a floor plate that sets a thing off is walked round where there is room.
// - **What moves** (`WayThing`): every solid brush of the level, its lock and its state with it, so
//   the search feels out anew what a change can have touched. There are no carries: a campaign's
//   lifts are moved by its scripts, and the plan says when he boards one.
//
// `RtcwWayLevel` holds what the search's callbacks read: read it anew each turn, and keep it where
// it is while the search has it.
//
// ge:summary Return to Castle Wolfenstein's campaign as a level for the shared way search
// ge:keywords rtcw tester way-finding way_level way_zone body door breakable trap ladder cover
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"
#include "shooterbots/way_level.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace sb = ge::shooterbots;

inline constexpr float kRtcwRun = 256;  // how fast he runs, units a second

// The player's body as the search reads it: its run is his sprint, which only a leap takes.
const sb::WayWalker& rtcw_way_body();

// The level round the player in one slot, as it stood when it was last read.
class RtcwWayLevel {
 public:
  RtcwWayLevel() = default;
  RtcwWayLevel(const RtcwWayLevel&) = delete;
  RtcwWayLevel& operator=(const RtcwWayLevel&) = delete;

  // Reads it; `r` must outlive the asking. What it returns points in here.
  sb::WayLevel read(const RtcwGameRules& r, int32_t slot);

  const RtcwGameRules* rules = nullptr;
  int32_t slot = 0;
  std::vector<RtcwEnt> ents;      // the level's, what gives way left out
  std::vector<RtcwEnt> unbarred;  // and what is shut to him too
  std::vector<sb::WayZone> zones;
  std::vector<sb::WayThing> things;
  std::vector<RtcwShared> outs;  // the ways out: he falls no further than into one
};

// Whether a trigger is a way out of the level.
bool rtcw_way_out(const RtcwGameRules& r, const RtcwSpEntity& e);

// Whether one who stands at `at` is in water to the waist, and so swims.
bool rtcw_way_swims(const RtcwGameRules& r, sh::Vec3f at);
// Whether one under water at `at` comes to air when he swims straight up.
bool rtcw_way_air(const RtcwGameRules& r, int32_t slot, sh::Vec3f at);

// Whether a gun or a touch breaks it; what only a charge brings down is a wall to him.
bool rtcw_way_breaks(const RtcwGameRules& r, int32_t entity);

// The leaf of `door`'s doorway that the player gets open: itself when it is not locked, else one of
// its team that is not (a lock may name one leaf of two); nullptr when none is.
const RtcwDoorPart* rtcw_way_leaf(const RtcwGameRules& r, const RtcwDoorPart& door);
// Whether `door` has come to rest open: one built to stay open never says so itself.
bool rtcw_stands_open(const RtcwGameRules& r, const RtcwDoorPart& door);

}  // namespace shooters_edge::server
