// A MOUNTED GUN OF THE LEVEL as both halves of single player know it: the rules turn, fire and
// break it (rtcw_game_mounted.hpp), the campaign's characters look along it (rtcw_campaign_mount).
//
// ge:summary Return to Castle Wolfenstein's mounted guns as the level keeps them: arcs, health, who
// ge:summary holds one and where it is to point
// ge:keywords rtcw mounted-gun misc_mg42 gun-post harc varc grabarc gun-hold
// ge:skill shooter
// ge:test tests/rtcw_game_mounted_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooter/vec.hpp"

namespace shooters_edge::server {

// How a gun is held. One who asks to leave holds on until the gun has swung back to its rest; one
// who fell off has let go already, though nobody else takes the gun before it is back.
enum class RtcwGunHold : uint8_t { kNone, kManned, kLeaving, kDropped };

struct RtcwGunPost {
  int32_t entity = 0;
  int32_t base = -1;        // the entity it stands on, -1: none
  ge::shooter::Vec3f rest;  // the angles it rests at
  float arc_h = 0;          // degrees to each side of rest
  float arc_v = 0;          // degrees up; half as many down
  float grab_arc = 0;       // half the arc behind it a player may take it from (0: all behind)
  float accuracy = 1;       // a character's shots stray by one over this
  int32_t damage = 0;       // of a character's round, 0: the usual
  int32_t health = 0, base_health = 0;
  int32_t user = -1;  // a client's slot
  RtcwGunHold hold = RtcwGunHold::kNone;
  bool high = false;          // a character may point it further down
  bool wrecked = false;       // nobody takes it any more
  ge::shooter::Vec3f wanted;  // the angles it turns to
  int32_t next_think = 0;     // ms
  int32_t strained_at = 0;    // ms: its character first pulled past its arc, 0: it does not
  int32_t flash = -1;         // the entity of the flame at its muzzle
  int32_t flash_until = 0;    // ms
  // A match's alone.
  ge::shooter::Vec3f taken_from;  // where its user stood as it took the gun
  int32_t swings_until = 0;       // ms: it turns, after its user or to its rest, until then
};

inline RtcwGunPost* rtcw_gun_at(std::vector<RtcwGunPost>& guns, int32_t entity) {
  for (RtcwGunPost& g : guns)
    if (g.entity == entity) return &g;
  return nullptr;
}
// The gun the client in `slot` holds on to, null: none.
template <class Guns>
auto rtcw_gun_of(Guns& guns, int32_t slot) -> decltype(guns.data()) {
  for (auto& g : guns)
    if (g.user == slot && (g.hold == RtcwGunHold::kManned || g.hold == RtcwGunHold::kLeaving))
      return &g;
  return nullptr;
}

}  // namespace shooters_edge::server
