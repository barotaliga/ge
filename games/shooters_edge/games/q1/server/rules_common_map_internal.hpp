// The map things the shared rules spawn, the parts their files share (variant.hpp): the doors'
// reach, the flames started, and the movers' sounds and fields the doors, plats and buttons use.
// Not part of the public API.
//
// ge:summary The shared rules' map things: the helpers common_map*.cpp share
// ge:keywords rules-common map-things movers mover-sounds
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/q1/server/rules_variant.hpp"

namespace shooters_edge::server::rules::SE_RULES_NS {
namespace detail::common_map {
constexpr int kDoorApart = 4;
constexpr int kDoorGold = 8;
constexpr int kDoorSilver = 16;
constexpr int kDoorToggle = 32;  // opens on one use and stays, shuts on the next

inline void flame_start(A& q, int32_t mdl, float fr) {
  // Quake's rules: a flame (not the globe) crackles where it burns.
  if (quake_rules(q) && (mdl != q.s(s_s_light_spr))) {
    q.precache_sound(q.s(s_fire1_wav));
    q.ambientsound(q.v(q.self(), q.L.f.origin), q.s(s_fire1_wav), 0.5f, kAttnStatic);
  }
  q.precache_model(mdl);
  q.setmodel(q.self(), mdl);
  q.set_f(q.self(), q.L.f.frame, fr);
  q.makestatic(q.self());
}

void plat_sounds(A& q);
void button_sounds(A& q);
void plat_spawn_field(A& q);
void plat_go_up(A& q);
void button_fire(A& q);
Vec3 far_end(A& q, int32_t me);

}  // namespace detail::common_map

}  // namespace shooters_edge::server::rules::SE_RULES_NS
