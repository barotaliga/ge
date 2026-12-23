// THE TESTER'S WAYS THROUGH A LEVEL (rtcw_tester.hpp): places a player can stand, a cell apart,
// found by moving his box through the level's own collision, and the shortest way over them. The
// characters' bot maps end at what no character passes; this knows every way a player has.
//
// - **A place** is a cell of the plan with the floor under it. From one the box goes to each of
//   the eight round it as the player's move would: up a step, across, and down on the floor there.
//   Where standing does not fit, it is tried crouched; where a step is not enough, a jump's height.
//   A floor lower than `kDrop` is too deep to fall, and one too steep to stand on is slid down. A
//   ladder's face ahead leads up it to the first ledge the box goes on to; one under the edge he
//   stands at leads down to the floor at its foot. A gap is leapt with a run before it. What would
//   kill him where it stands is a wall.
// - **Water** he cannot wade is swum at its top, and he drops into it from any height. He dives to
//   its floor, goes along there, and rises beside a wall to the first opening in it.
// - **What opens is open**: doors (but those locked for good, or to a switch away from them),
//   what breaks, and every body are left out of the collision, as the player gets past them. A door
//   that stands open is a wall where it stands, and the rest of the level's brushes stand where
//   they are when the way is asked for.
// - **The way** (`rtcw_way_find`): the cheapest over the places, by the distance with a jump, a
//   crouch and a fall costing more, to the first place where his box, or his fall to it, meets the
//   goal's. The places are kept, so a level is felt out once, but for those beside or on a thing
//   that may move (a lock that opens, a lift): they are felt out anew every `kDoubtMs`.
//   `rtcw_way_forget` has those about a place felt anew, as when a door stands open in the way.
// - **Cover** (`rtcw_way_cover`): the same search for the nearest place out of the enemies' sight.
//
// ge:summary Return to Castle Wolfenstein's tester's ways: standing places and the way over them
// ge:keywords rtcw tester pathfinding navigation grid standing-places a-star ladder crouch jump
// ge:skill shooter bots
// ge:test tests/rtcw_tester_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

// How the player gets to a place from the one before.
enum class RtcwGait : uint8_t {
  kWalk,
  kCrouch,
  kJump,
  kFall,
  kClimb,
  kDescend,
  kSwim,
  kLeap,
  kStride
};

struct RtcwWayPoint {
  sh::Vec3f at;  // his origin, standing there
  RtcwGait gait = RtcwGait::kWalk;
  bool brink = false;   // it goes deep down beside him there
  bool exact = false;   // a step aside there sets a thing off: he goes slowly, to the very place
  sh::Vec3f in;         // up or down a ladder: into its face
  bool narrow = false;  // in line with a gap he only just fits: to the very place
};

// A place's way out: the place it leads to, how, and its cost in units.
struct RtcwWayOut {
  int32_t to = 0;
  float cost = 0;
  RtcwGait gait = RtcwGait::kWalk;
  sh::Vec3f in;  // into the ladder's face
};
struct RtcwStand {
  sh::Vec3f at;
  bool felt = false;    // its ways out are known
  bool shaky = false;   // what he stood on there may be gone: its height is taken anew
  bool steep = false;   // too steep to stand on: he slides on down
  bool brink = false;   // and one goes deep down
  bool wet = false;     // he floats at the top of water
  bool narrow = false;  // in line with a gap he only just fits
  std::vector<RtcwWayOut> out;
};

struct RtcwWays {
  std::vector<RtcwStand> stands;
  std::unordered_map<int64_t, int32_t> by_cell;
  std::vector<RtcwEnt> ents;           // the level's, what opens left out
  int32_t felt = 0;                    // places felt out so far
  int32_t most = 400'000;              // places one asking may look at
  std::map<int32_t, sh::Vec3f> stops;  // what shuts a way off, by entity, and where he last met it
  std::vector<std::pair<sh::Vec3f, sh::Vec3f>> plates;  // what a step on it sets off, by its box
  std::vector<int32_t> doubted;  // places something of the level that may move has to do with
  int32_t doubted_at = 0;        // level ms they were last felt out anew
  // How each entity stood (its box's foot, its angles) when last felt out against.
  std::vector<std::pair<sh::Vec3f, sh::Vec3f>> stood;
};

// The way of the player in `slot` from where he is to a place whose box meets `lo`..`hi`, and
// touches the entity `trigger` when one is given; empty when there is none. For the switch
// `handled` he comes to where he sees it, when he can: not behind a wall it is on the other side
// of.
std::vector<RtcwWayPoint> rtcw_way_find(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                        sh::Vec3f lo, sh::Vec3f hi, int32_t trigger = -1,
                                        int32_t handled = -1);
// Whether one who stands at `at` is in water to the waist, and so swims.
bool rtcw_way_swims(const RtcwGameRules& r, ge::shooter::Vec3f at);
// Whether one under water at `at` comes to air when he swims straight up.
bool rtcw_way_air(const RtcwGameRules& r, RtcwWays& ways, int32_t slot, sh::Vec3f at);

// Whether a gun or a touch breaks it; what only a charge brings down is a wall to him.
bool rtcw_way_breaks(const RtcwGameRules& r, int32_t entity);

// The way to the nearest place none of `eyes` sees a player standing at, no dearer than `most`
// units; empty when there is none.
std::vector<RtcwWayPoint> rtcw_way_cover(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                         std::span<const sh::Vec3f> eyes, float most);
// The way to the nearest place that sees `mark` (a point of `entity`) from at least `clear` units
// off, and `most` at the most.
std::vector<RtcwWayPoint> rtcw_way_sight(const RtcwGameRules& r, RtcwWays& ways, int32_t slot,
                                         sh::Vec3f mark, int32_t entity, float clear, float most);
// The leaf of `door`'s doorway that the player gets open: itself when it is not locked, else one of
// its team that is not (a lock may name one leaf of two); nullptr when none is.
const RtcwDoorPart* rtcw_way_leaf(const RtcwGameRules& r, const RtcwDoorPart& door);
// The ways out of the places within `within` of `at` are felt out anew when next asked for.
void rtcw_way_forget(RtcwWays& ways, sh::Vec3f at, float within);
// Whether `door` has come to rest open: one built to stay open never says so itself.
bool rtcw_stands_open(const RtcwGameRules& r, const RtcwDoorPart& door);

}  // namespace shooters_edge::server
