// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE'S AND QUAKEWORLD'S OWN PLAYER MOVE: one command moves one player by its own duration, in
// 32-bit floats over clip hulls, as the game's server and its predicting client both run it. The
// games keep this copy of the move's steps for themselves, so the shooter kit's move
// (shooter/pmove.hpp) can change for other games without a QuakeWorld player feeling it: what
// plays Quake or QuakeWorld names this move in its settings (`MoveSettings::step`), and the kit's
// `player_move` and `run_command` hand every command to it.
//
// The command's order, the state and the settings are the kit's (shooter/pmove.hpp lists the
// steps); the rules of each step are stated beside it in q1_move.cpp. The box is carried by the
// collision set the settings name (shooter/slide.hpp), Quake's own when none.
//
// Pure, allocation-free, no clock, transcendentals through core's libm only. Held to its bits by
// tests/classic_q1_move_test.cpp over the recorded scenarios (tests/golden/shooter_recording.txt).
//
// ge:summary Quake's and QuakeWorld's own player move: the copy their servers and clients run
// ge:keywords q1-move q1_player_move q1_plays player-move pmove quakeworld quake move-step own-copy
// ge:keywords friction accelerate air-accelerate strafe-jump jump waterjump swim fly spectator
// ge:skill classic shooter
// ge:test tests/classic_q1_move_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include "shooter/pmove.hpp"

namespace ge::classic {

// One command of at most 50 ms on Quake's own move (`settings.step` is not read).
ge::shooter::MoveResult q1_player_move(ge::shooter::MoveState& state,
                                       const ge::shooter::MoveCmd& cmd,
                                       const ge::shooter::MoveSettings& settings,
                                       const ge::shooter::MoveWorld& world);

// Names Quake's move as the one these settings' players move by.
inline void q1_plays(ge::shooter::MoveSettings& settings) { settings.step = &q1_player_move; }

}  // namespace ge::classic
