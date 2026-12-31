// THE MOUNTED GUNS OF A MULTIPLAYER MATCH in Return to Castle Wolfenstein. They are spawned, take
// harm and are named as the campaign's are (rtcw_game_mounted.hpp); how they are held is their own.
//
// - **Taken** by a player who stands behind it with the gun's foot less than 40 units above its
//   own middle, on its feet, no grenade live and no sniper's scope up. A second press lets go at
//   once: there is no waiting for it to swing back.
// - **Held**, the player stands 36 units behind and the gun follows the view, which the player's
//   own move keeps within the gun's arcs and to a speed of turning (`rtcw_match_gun_hold`). A
//   player more than 96 units off, or dead, has let go. Whoever would be left standing inside
//   something is put back where they took it.
// - **Fired** by the player's own move, a round every tenth of a second: 20 points, along the view
//   from 16 units over the gun's middle, straying 100 units in 8192. The stray comes of a number
//   that is told with the mark, so that every client draws the same tracer.
// - **Broken** (350 points at its base; one without a base falls to blasts alone), it smokes until
//   an engineer's pliers have mended it: 86 strokes, each of which costs a little of the charge.
//   Mended, one on a base breaks at the first blast that reaches the gun itself.
//
// ge:summary Return to Castle Wolfenstein's mounted guns in a match: held, fired, broken, mended
// ge:keywords rtcw match mounted-gun misc_mg42 mount fire-arc repair pliers engineer smoking
// ge:skill shooter
// ge:test tests/rtcw_match_mounted_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwGunPost;

// Multiplayer's own numbers: the kept value that says a player is at a mounted gun, the gun's
// type; and what a gun can take.
inline constexpr int32_t kRtcwMpKeptMountedGun = 12;
inline constexpr int32_t kRtcwMpTypeMountedGun = 39;
inline constexpr int32_t kRtcwMatchGunHealth = 350;

// The player in `slot` uses `entity`: true when that is a gun it now holds.
bool rtcw_match_gun_take(RtcwGameRules& r, int32_t entity, int32_t slot);
// Lets go of the gun `slot` holds; false when it holds none.
bool rtcw_match_gun_leave(RtcwGameRules& r, int32_t slot);
// What the move of `slot` needs of the gun it holds; all zero for none.
ge::classic::RtcwMountedGun rtcw_match_gun_hold(const RtcwGameRules& r, int32_t slot);
// After the move of `slot`.
void rtcw_match_gun_touch(RtcwGameRules& r, int32_t slot);
void rtcw_match_gun_fire(RtcwGameRules& r, int32_t slot);
void rtcw_match_guns_frame(RtcwGameRules& r);
void rtcw_match_gun_break(RtcwGameRules& r, RtcwGunPost& g);
void rtcw_match_gun_free(RtcwGameRules& r, RtcwGunPost& g);
// The pliers of `slot` at `entity`; false when that is no broken gun.
bool rtcw_match_gun_mend(RtcwGameRules& r, int32_t entity, int32_t slot);

}  // namespace shooters_edge::server
