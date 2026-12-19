// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bots' movement numbers read from the bot library's settings (q3_aas_move.hpp).
//
// ge:summary Quake III Arena's bot physics: the movement numbers read from the bot settings
// ge:keywords q3 aas bot-physics phys-settings q3_aas_physics_from
// ge:skill bots shooter gen3
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_aas_move.hpp"

#include <string_view>

namespace shooters_edge::server {

Q3AasPhysics q3_aas_physics_from(const Q3BotSettings& settings) {
  const auto n = [&](std::string_view name) { return q3_bot_setting_number(settings, name); };
  Q3AasPhysics p;
  p.friction = n("phys_friction");
  p.stop_speed = n("phys_stopspeed");
  p.gravity = n("phys_gravity");
  p.water_friction = n("phys_waterfriction");
  p.water_gravity = n("phys_watergravity");
  p.max_velocity = n("phys_maxvelocity");
  p.max_walk = n("phys_maxwalkvelocity");
  p.max_crouch = n("phys_maxcrouchvelocity");
  p.max_swim = n("phys_maxswimvelocity");
  p.walk_accel = n("phys_walkaccelerate");
  p.air_accel = n("phys_airaccelerate");
  p.swim_accel = n("phys_swimaccelerate");
  p.max_step = n("phys_maxstep");
  p.max_steepness = n("phys_maxsteepness");
  p.max_water_jump = n("phys_maxwaterjump");
  p.max_barrier = n("phys_maxbarrier");
  p.jump_speed = n("phys_jumpvel");
  return p;
}

}  // namespace shooters_edge::server
