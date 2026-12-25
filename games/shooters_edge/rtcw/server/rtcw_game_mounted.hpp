// MOUNTED GUNS in Return to Castle Wolfenstein's campaign (`misc_mg42`): a gun on a tripod that a
// player or a character takes hold of, turns within its arc and fires.
//
// - **Spawn** (`rtcw_mounted_spawn`, `rtcw_mounted_finish`): the map's entity is the gun, 24 units
//   above its place, which bodies pass through and rounds miss; under it stands its base, which
//   stops both. Each has the gun's health.
// - **Taken** (`rtcw_mounted_activate`) by a use from behind it, standing, with no scope at the
//   eye and no grenade lit; a player's taking it uses what the gun names. A second use
//   (`rtcw_mounted_leave`) asks to leave: the gun swings back to its rest and lets go there.
// - **Held** (`rtcw_mounted_touch`, after its user's move): the gun follows the user's eyes, at
//   most 30 degrees every 50 ms and within its arcs, a player's view kept to where it could go; the
//   user is stood 36 units behind it. A character that pulls past the arc for 750 ms falls off.
// - **A frame** (`rtcw_mounted_frame`): each gun moves every 50 ms. With the trigger down it fires
//   every tenth of a second from 40 units ahead of its middle: 18 points a round, 9 for a
//   character's (or what the map says), straying 200 units in 8192. A user who dies, or a
//   character more than 46 units off, loses it.
// - **Harm** (`rtcw_mounted_harm`): a base or a gun out of health is a wreck; its user is thrown
//   off at once and nobody takes it again. Naming the gun (`rtcw_mounted_use`) throws its user off
//   too.
//
// A match's guns are spawned, broken and named here too; how they are held is
// rtcw_match_mounted.hpp's.
//
// Not yet: the client's own view behind the gun, and the crosshair's hint over it.
//
// ge:summary Return to Castle Wolfenstein's mounted guns in the campaign: taken, turned, fired,
// ge:summary broken
// ge:keywords rtcw mounted-gun misc_mg42 mount dismount fire-arc view-lock muzzle-flash wreck
// ge:skill shooter
// ge:test tests/rtcw_game_mounted_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/rtcw/server/rtcw_mounted_gun.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwSpEntity;

inline constexpr int32_t kRtcwTypeMountedGun = 22;
inline constexpr int32_t kRtcwSpEventFireMountedGun = 44;
// The kept value that says a client is at a mounted gun.
inline constexpr int kRtcwKeptMountedGun = 14;

// Entity `e.number` made a gun; false when it is none. `rtcw_mounted_finish`, once the map's
// entities are all spawned, gives the guns their bases.
bool rtcw_mounted_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
void rtcw_mounted_finish(RtcwGameRules& r);
// The client in `slot` uses `entity`: true when that is a gun it now holds.
bool rtcw_mounted_activate(RtcwGameRules& r, int32_t entity, int32_t slot);
// The client in `slot`, holding a gun, asks to leave it.
void rtcw_mounted_leave(RtcwGameRules& r, int32_t slot);
// After the move of the client in `slot`.
void rtcw_mounted_touch(RtcwGameRules& r, int32_t slot);
void rtcw_mounted_frame(RtcwGameRules& r);
// Whether `entity` is a gun or a gun's base; and a blow of `damage`, eased by the skill, at it,
// true when it is.
bool rtcw_mounted_part(const RtcwGameRules& r, int32_t entity);
bool rtcw_mounted_harm(RtcwGameRules& r, int32_t entity, int32_t damage);
// The gun `entity` named by something: true when it is one.
bool rtcw_mounted_use(RtcwGameRules& r, int32_t entity);

}  // namespace shooters_edge::server
