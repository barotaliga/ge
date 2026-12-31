// Quake II's arrival through a teleporter or a push on its packed move state: where the
// teleporters' table (classic/teleporters.hpp) puts the player, written into the move's own
// integers, so the prediction and the server land him alike.
//
// ge:summary Quake II's teleport and push arrival written into the packed move state
// ge:keywords q2_teleport_state q2_push_state teleport-arrival push-arrival predict-teleport
// ge:skill classic shooter
// ge:test tests/classic_teleporters_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <cstdint>

#include "shooter/teleport_ahead.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"

namespace ge::classic {

// Quake II's arrival on its packed state: there, still, held, the view turned to the teleporter's
// angles from those of the command that touched it (`cmd_angles`, 65536ths of a turn). One of
// Quake's teleporters, met on one of its maps (no hold, a velocity): there at that velocity, free.
void q2_teleport_state(Q2State& s, const ge::shooter::Teleporter& t, const int16_t cmd_angles[3]);
// Quake II's push on its packed state: the velocity, each axis held to ±4095, off the ground.
void q2_push_state(Q2State& s, const ge::shooter::Teleporter& t);

}  // namespace ge::classic
