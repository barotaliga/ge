// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE'S OWN ENTITY PHYSICS: every entity that is not a player run once a frame by its movetype
// (the pusher, the toss, the step, noclip), thinking as due, gravity, the water check and the new
// missile, as Quake's and QuakeWorld's servers run them. Every classic game owns its entities'
// physics; this is Quake's copy of the rules, so the shooter kit's frame (shooter/physics.hpp,
// shooter/push.hpp) can change without a Quake level playing differently. A server that plays
// Quake names it in its settings (`ServerSettings::physics`), and the kit's frame and each of its
// rules hand their call to it.
//
// The rules are stated in shooter/physics.hpp and shooter/push.hpp and beside each step in
// q1_physics.cpp and q1_push.cpp. Held by tests/classic_q1_physics_test.cpp over the recorded
// flights (tests/golden/shooter_toss_recording.txt) and by the campaign's goldens.
//
// ge:summary Quake's own entity physics: the copy of the physics frame its servers run
// ge:keywords q1-physics q1_physics physics-steps own-copy toss step pusher think gravity quake
// ge:skill classic shooter
// ge:test tests/classic_q1_physics_test.cpp
#pragma once

#include "shooters_edge/games/q1/defs/q1_built.hpp"

#include "shooter/physics.hpp"

namespace ge::classic {

// Quake's own physics frame and its rules.
const ge::shooter::PhysicsSteps* q1_physics();

}  // namespace ge::classic
