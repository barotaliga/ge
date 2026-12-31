// QUAKE III ARENA'S MISSILE FLOWN AHEAD: where one not yet thrown, or one in the air, will burst
// and when, by the flight every missile takes (q3_missile_flight.cpp) through the world as it
// stands now: the same frames, the same sweep, the same bounce. Nothing is spawned and nobody is
// told.
//
// What moves is taken to stand still: a player walks out of a grenade's way or into it.
//
// ge:summary Quake III Arena's missile flown ahead: where a grenade will burst, and when
// ge:keywords q3 missile-ahead foresee-grenade predict-burst grenade-flight bounce fuse
// ge:skill shooter bots
// ge:test tests/shooters_edge_q3_tricks_test.cpp
#pragma once

#include <cstdint>

#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"

namespace shooters_edge::server {

struct Q3Game;
struct Q3Ent;

struct Q3ForeseenBurst {
  bool bursts = false;       // false: it is lost in the sky
  int32_t after_ms = 0;      // from now until it bursts
  int32_t lands_ms = 0;      // from now until it first touches something
  int32_t hit = -1;          // the player or the thing it bursts on, -1: its time ran out
  ge::shooter::Vec3f place;  // where it bursts
};

// `weapon`'s missile on `path` from now on, thrown by client `owner`, with `life_ms` to live.
Q3ForeseenBurst q3_missile_ahead(Q3Game& g, ge::classic::Q3Trajectory path, int32_t weapon,
                                 int32_t owner, int32_t life_ms);
// One in the air (or at rest on the ground).
Q3ForeseenBurst q3_missile_ahead(Q3Game& g, const Q3Ent& missile);

}  // namespace shooters_edge::server
