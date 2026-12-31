// WHERE A SINGLE PLAYER CHARACTER HIDES, HUNTS AND WAITS, as a slot's record and pure answers over
// it: the place it hides at, the trail it follows after an enemy out of sight, and the spot it
// attacks from.
//
// - **Its place**: how far it still is (`rtcw_cast_cover_left`; a height counts a fifth, no place
//   is no way at all), and what makes a run to it a bad one: it brings the character nearer an
//   enemy within 128 (`rtcw_cast_closes_in`), or it runs at one within 256
//   (`rtcw_cast_runs_into`).
// - **The hunt** (`rtcw_cast_hunt_step`): from mark to mark of the trail the enemy leaves when it
//   goes out of sight (rtcw_cast_seen.hpp), each reached within 32. With no mark laid yet it stays
//   by the last place seen. At the last mark it stops 4 seconds, turning 45 to 90 degrees either
//   way every 0.7 to 1.7 seconds after the first (`rtcw_cast_hunt_turn`), then waits in ambush.
//
// ge:summary Return to Castle Wolfenstein's character cover: its place, the hunt along a trail
// ge:keywords rtcw cast cover hiding-place hunt trail ambush attack-spot take-cover
// ge:skill shooter
// ge:test tests/rtcw_cast_cover_test.cpp
#pragma once

#include <cstdint>

#include "core/prng.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast_seen.hpp"

namespace shooters_edge::server {

// What a slot keeps of its cover, hunt and attack spot (times are ms of level time).
struct RtcwCover {
  ge::shooter::Vec3f place;  // where it hides
  ge::shooter::Vec3f watch;  // in ambush: where it expects its enemy
  ge::shooter::Vec3f spot;   // where it attacks from
  int32_t spot_until = 0;    // it goes to `spot` through
  int32_t spot_look_at = 0;  // it looks for one again after
  int32_t hunted_at = 0;     // someone last hunted it
  int32_t mark = 0;          // the trail's mark it hunts to
  int32_t stop_until = 0;    // at the last mark, it looks round through (0: still hunting)
  int32_t turn_at = 0;       // it turns there after
  bool has_place = false;
  bool ducks = false;    // its place hides it only crouched
  bool settled = false;  // its place was moved to where its way already hid it
};

float rtcw_cast_cover_left(const RtcwCover& c, ge::shooter::Vec3f origin);
bool rtcw_cast_closes_in(ge::shooter::Vec3f origin, ge::shooter::Vec3f end,
                         ge::shooter::Vec3f enemy);
bool rtcw_cast_runs_into(ge::shooter::Vec3f origin, ge::shooter::Vec3f velocity,
                         ge::shooter::Vec3f enemy);

enum class RtcwHuntStep : uint8_t {
  kGo,     // towards `to`
  kStay,   // it looks round
  kAmbush  // it waits in ambush for what left the mark at `to`
};
void rtcw_cast_hunt_start(RtcwCover& c);
RtcwHuntStep rtcw_cast_hunt_step(RtcwCover& c, const RtcwSeen& enemy, ge::shooter::Vec3f origin,
                                 int32_t now, ge::shooter::Vec3f& to);
// The yaw it looks along while it stays.
float rtcw_cast_hunt_turn(RtcwCover& c, float yaw, int32_t now, ge::core::Rng& rng);

}  // namespace shooters_edge::server
