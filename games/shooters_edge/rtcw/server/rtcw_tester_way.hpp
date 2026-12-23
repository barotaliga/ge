// THE TESTER'S WAYS THROUGH A LEVEL (rtcw_tester.hpp), found by the shared search
// (kits/shooterbots/way.hpp): this is what the campaign hands it. The characters' bot maps end at
// what no character passes; the search feels out every way the player's own body has.
//
// - **The body** (`rtcw_way_body`): the player's box, his run and his jump, how a ladder and water
//   take him, and what a fall costs him in this game.
// - **What gives way** is left out of the sweeps and is a zone instead (`open`): a door his hand
//   opens, and what a shot breaks. A door that stands open is a wall where it stands; one locked
//   for good, or to a switch away from it, is one too, and a `bar` when it is asked what shuts a
//   place off (`rtcw_way_bars`). Bodies are left out: they move.
// - **What does harm** is a `risk`: a field that takes much at a touch is never gone through while
//   it is on, and a floor plate that sets a thing off is walked round where there is room.
// - **What moves** (`WayThing`): every solid brush of the level, its lock and its state with it, so
//   the search feels out anew what a change can have touched. There are no carries: a campaign's
//   lifts are moved by its scripts, and the plan says when he boards one.
//
// One level's ways are kept together (`RtcwWays`) and shared by the copies of whoever asks: a bot
// put back to an earlier save knows the level still, and the search sees for itself what stands
// elsewhere since.
//
// ge:summary Return to Castle Wolfenstein's campaign as a level for the shared way search
// ge:keywords rtcw tester way-finding way_level way_zone body door breakable trap ladder cover
// ge:skill shooter bots shooterbots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "shooter/vec.hpp"
#include "shooterbots/way.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace sb = ge::shooterbots;

inline constexpr float kRtcwRun = 256;  // how fast he runs, units a second

// The player's body as the search reads it: its run is his sprint, which only a leap takes.
const sb::WayWalker& rtcw_way_body();

// A level's ways as far as they are known, and the level as the last asking left it. A copy knows
// the same level and learns with it.
struct RtcwWays {
  struct Known {
    sb::WayMemory memory{rtcw_way_body()};
    sb::WaySearch search{memory};
    std::vector<RtcwEnt> ents;      // the level's, what gives way left out
    std::vector<RtcwEnt> unbarred;  // and what is shut to him too
    std::vector<sb::WayZone> zones;
    std::vector<sb::WayThing> things;
  };
  std::shared_ptr<Known> known = std::make_shared<Known>();
};

// The way of the player in `slot` from where he is to a place whose box meets `lo`..`hi`, and
// touches the entity `trigger` when one is given; not found when there is none. For the switch
// `handled` he comes to where he sees it, when he can: not behind a wall it is on the other side
// of. No way longer than `most_s` is looked for: a wide lake takes a minute to look through.
sb::Way rtcw_way_find(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, sh::Vec3f lo,
                      sh::Vec3f hi, int32_t trigger = -1, int32_t handled = -1,
                      float most_s = sb::kWayNever);
// What stands shut between him and that box, the first he comes to first; empty when a way is open
// or nothing that could be opened would make one.
std::vector<int32_t> rtcw_way_bars(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                   sh::Vec3f lo, sh::Vec3f hi);
// Whether one who stands at `at` is in water to the waist, and so swims.
bool rtcw_way_swims(const RtcwGameRules& r, sh::Vec3f at);
// Whether one under water at `at` comes to air when he swims straight up.
bool rtcw_way_air(const RtcwGameRules& r, int32_t slot, sh::Vec3f at);

// Whether a gun or a touch breaks it; what only a charge brings down is a wall to him.
bool rtcw_way_breaks(const RtcwGameRules& r, int32_t entity);

// The way to the nearest place none of `eyes` sees a player standing at, no more than `most`
// seconds off.
sb::Way rtcw_way_cover(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                       std::span<const sh::Vec3f> eyes, float most);
// The way to the nearest place that sees `mark` (a point of `entity`) from at least `clear` units
// off, and `most` at the most, with nothing nearer than `room` over or under the line.
sb::Way rtcw_way_sight(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, sh::Vec3f mark,
                       int32_t entity, float clear, float most, float room);
// The leaf of `door`'s doorway that the player gets open: itself when it is not locked, else one of
// its team that is not (a lock may name one leaf of two); nullptr when none is.
const RtcwDoorPart* rtcw_way_leaf(const RtcwGameRules& r, const RtcwDoorPart& door);
// What is known of the places within `within` of `at` is felt out anew when next asked for.
void rtcw_way_forget(RtcwWays& ways, sh::Vec3f at, float within);
// Whether `door` has come to rest open: one built to stay open never says so itself.
bool rtcw_stands_open(const RtcwGameRules& r, const RtcwDoorPart& door);

}  // namespace shooters_edge::server
