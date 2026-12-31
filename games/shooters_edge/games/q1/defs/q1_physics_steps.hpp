// The rules of Quake's own physics as its two files call each other (q1_physics.cpp, q1_push.cpp);
// nothing else includes this: a server names the whole set by `q1_physics()` (q1_physics.hpp).
//
// ge:summary Quake's own physics rules declared for its two files: the frame's and the pusher's
// ge:keywords q1-physics internal q1_run_think q1_push_entity q1_physics_pusher q1_push_move
// ge:skill classic shooter
// ge:test tests/classic_q1_physics_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include "shooters_edge/games/q1/defs/q1_physics.hpp"

namespace ge::classic {

bool q1_run_think(ge::shooter::Server& sv, int e, double dt);
void q1_run_entity(ge::shooter::Server& sv, int e, double dt);
void q1_physics_toss(ge::shooter::Server& sv, int e, double dt,
                     ge::shooter::HullTrace* last = nullptr);
void q1_physics_step(ge::shooter::Server& sv, int e, double dt);
int q1_fly_move(ge::shooter::Server& sv, int e, float time, ge::shooter::HullTrace* wall = nullptr);
ge::shooter::HullTrace q1_push_entity(ge::shooter::Server& sv, int e, ge::shooter::Vec3f push);
void q1_check_water_transition(ge::shooter::Server& sv, int e);
void q1_bound_velocity(ge::shooter::Server& sv, int e);
void q1_run_new_missile(ge::shooter::Server& sv);
void q1_physics_frame(ge::shooter::Server& sv, double frametime);
void q1_physics_pusher(ge::shooter::Server& sv, int e, double dt);
bool q1_push_move(ge::shooter::Server& sv, int pusher, ge::shooter::Vec3f move);

}  // namespace ge::classic
