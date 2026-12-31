// HOW A MISSILE FLIES, over the entity space: one advance of it, its bounce, where it will burst,
// and how a grenade leaves a hand. The game runs its missiles through `rtcw_missile_advance` and
// `rtcw_missile_bounce`; what looks ahead (rtcw_campaign_grenade.hpp) steps a copy through the
// same two, so a throw is judged by the flight it would have.
//
// - **An advance** (`rtcw_missile_advance`): its box swept from where it is to where its path is at
//   the new time, ignoring its owner. One that starts in something solid has hit it at once.
// - **A bounce** (`rtcw_missile_bounce`): off the plane it hit, as fast as it came at the moment it
//   hit, keeping 0.65 of its speed, 0.25 when it is heavy (dynamite), 0.04 under water; its path
//   starts anew one unit off the plane. On a floor, slower than 40, it comes to rest.
// - **Looking ahead** (`rtcw_missile_foresee`): steps of 100 ms up to its fuse's end. A missile
// that
//   starts in a solid, or meets a surface that swallows missiles (the sky), never bursts. One that
//   does not bounce, or is asked for its first hit only, ends there.
// - **A throw** (`rtcw_grenade_throw`): from beside the eye, 20 to the right, whole units; harder
//   the higher the hand aims, up to 800 a second (600 a heavier one, 400 dynamite) at 50 degrees
//   up, a tenth of it at 40 down. Aimed below level it is thrown underhand: from lower and further
//   out, level, 1.3 as hard. A wall between the eye and that point holds it at the wall. It flies
//   as if thrown 50 ms ago.
//
// ge:summary Return to Castle Wolfenstein's missiles in flight: advance, bounce, look ahead, throw
// ge:keywords rtcw missile grenade dynamite trajectory bounce predict throw underhand blast-radius
// ge:keywords rtcw_missile_advance rtcw_missile_bounce rtcw_missile_foresee rtcw_grenade_throw
// ge:skill shooter
// ge:test tests/rtcw_missile_path_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"

namespace shooters_edge::server {

// How a missile takes a hit: bits of its entity's flags, as clients are told them. Both together
// make a heavy bounce; `kRtcwMissileBounces` alone loses no speed.
inline constexpr int32_t kRtcwMissileBounces = 0x04000000, kRtcwMissileBouncesHalf = 0x08000000;
inline constexpr int32_t kRtcwMissileBounceMask = kRtcwMissileBounces | kRtcwMissileBouncesHalf;
// A surface that swallows the missiles that meet it.
inline constexpr int32_t kRtcwSurfaceSwallows = 0x10;

struct RtcwFlight {
  gc::RtcwTrajectory path;
  sh::Vec3f at;  // where it is now
  sh::Vec3f mins, maxs;
  int32_t owner = gc::kRtcwEntityNone;
  int32_t flags = 0;  // of kRtcwMissileBounceMask

  bool bounces() const { return (flags & kRtcwMissileBounceMask) != 0; }
};
// The missile `e` is.
RtcwFlight rtcw_missile_flight(const RtcwEnt& e);

// Moves it to `now`, or to what it hits: `fraction` 1 when nothing.
RtcwTrace rtcw_missile_advance(const RtcwGame& game, RtcwFlight& flight, int32_t now);

struct RtcwBounceAt {
  int32_t hit_ms = 0;  // when it hit
  int32_t now = 0;     // when its new path starts
  bool under_water = false;
};
// Off what it hit: false when it comes to rest there.
bool rtcw_missile_bounce(RtcwFlight& flight, const RtcwTrace& hit, const RtcwBounceAt& at);

enum class RtcwForesee : uint8_t { kBurst, kFirstHit };
struct RtcwMissileEnd {
  sh::Vec3f at;
  int32_t ms = 0;  // when
  bool bursts = false;
};
// Where it ends when it goes on from `now` with its fuse burning until `fuse_ms`.
RtcwMissileEnd rtcw_missile_foresee(const RtcwGame& game, RtcwFlight flight, int32_t now,
                                    int32_t fuse_ms, RtcwForesee what);

inline constexpr int32_t kRtcwGrenadeFuseMs = 2500, kRtcwDynamiteFuseMs = 5000;  // unless held lit
// The reach of what `weapon` (a grenade or dynamite) bursts with, in single player.
float rtcw_grenade_blast(int32_t weapon);

// How fast `weapon` leaves the hand at a view `pitch` (degrees, up below 0).
float rtcw_throw_speed(int32_t weapon, float pitch);
// How far over the aim a level or rising throw goes, a share of the way ahead.
inline constexpr float kThrowLift = 0.2F;

struct RtcwThrower {
  sh::Vec3f origin, view;
  float view_height = 0;
  int32_t slot = 0;
};
// What `weapon` thrown by `who` at `now` flies as.
RtcwFlight rtcw_grenade_throw(const RtcwGame& game, const RtcwThrower& who, int32_t weapon,
                              int32_t now);

}  // namespace shooters_edge::server
