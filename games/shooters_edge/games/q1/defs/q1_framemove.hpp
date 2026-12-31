// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE'S OWN ORIGINAL MOVE: the server's step for a walking player, run once a step with the
// player's latest command, as Quake's single-player server runs it. Quake keeps this copy of the
// steps for itself, so the shooter kit's original move (shooter/framemove.hpp) can change for
// other games without a Quake player feeling it: what plays Quake names these steps in its
// server's settings (`ServerSettings::frame_steps`), and the kit's `frame_think`,
// `frame_program_move` and `frame_move` hand every call to them.
//
// The step's order, its settings and its command are the kit's (shooter/framemove.hpp); the rules
// of each step are stated beside it in q1_framemove.cpp. Held by
// tests/classic_q1_framemove_test.cpp over the recorded steps (tests/golden/shooter_framemove.txt).
//
// ge:summary Quake's own original player move: the copy of the steps its servers run
// ge:keywords q1-framemove q1_frame_steps q1_plays original-move frame-steps own-copy quake
// ge:skill classic shooter
// ge:test tests/classic_q1_framemove_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include "shooter/framemove.hpp"
#include "shooters_edge/games/q1/defs/q1_move.hpp"
#include "shooters_edge/games/q1/defs/q1_physics.hpp"

namespace ge::classic {

// Quake's own steps of the original move.
const ge::shooter::FrameSteps* q1_frame_steps();

// Names Quake's own rules as the ones this server runs: the predicted move's steps (q1_move.hpp),
// the original move's, and the entities' physics (q1_physics.hpp).
inline void q1_plays(ge::shooter::ServerSettings& settings) {
  q1_plays(settings.move);
  settings.frame_steps = q1_frame_steps();
  settings.physics = q1_physics();
}

}  // namespace ge::classic
