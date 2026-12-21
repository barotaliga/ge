// THE FIRST PLACE ON A ROUTE THAT SOMEONE CAN SEE: a character that cannot reach what it is
// looking into (where a shot came from, a sound, an enemy) faces the first point along the route
// from THERE toward ITSELF that its own area sees, by the route cache's area sight
// (aas_cache.hpp), not by a trace.
//
// - **The areas**: each point's area with ways out, or the nearest one round it (`bot_way_area`);
//   none for either: no answer.
// - **At once**: both in one area, or the start's area seeing the viewer's: the start itself.
//   A viewer's area with no sight row (no floor point): no answer.
// - **Along the route** from the start's area toward the viewer's, at most 200 ways: each way's
//   time to the viewer must shrink (else no answer: a loop); a way into the viewer's area answers
//   the point it was taken from; a way into an area that sees the viewer's answers its end;
//   otherwise the walk goes on from that end. No route: no answer.
//
// ge:summary The first point on the route toward a viewer that the viewer's area sees
// ge:keywords bot first-seen area-sight route-cache look-toward investigate bot_first_seen
// ge:keywords aas_cache_sees route-walk
// ge:skill gen3 bots
// ge:test tests/gen3_bot_seen_route_test.cpp
#pragma once

#include <cstdint>

#include "gen3/aas_cache.hpp"
#include "gen3/bot_move.hpp"

namespace ge::gen3 {

// The most ways the route is walked.
inline constexpr int kFirstSeenMostWays = 200;

// The first point on the route from `start` toward `viewer`, using what `allowed` (tfl bits)
// lets a bot use, that `viewer`'s area sees by `cache` (the route cache of `lib`'s bot map; its
// tables seeded into `lib.routes` or not): true with it in `at`, false when there is none.
bool bot_first_seen(BotLib& lib, const AasCache& cache, sh::Vec3f start, sh::Vec3f viewer,
                    int32_t allowed, sh::Vec3f& at);

}  // namespace ge::gen3
