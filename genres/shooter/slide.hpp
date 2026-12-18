// Copyright (C) 1996-1997 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE'S COLLISION, as a set any game's body runs (collision.hpp), and the classic move's side of
// it: how the player's box is carried along its velocity for one command, what it does where the
// box meets a plane, and what it has under its feet.
//
// SLIDE: at most 4 bumps. Each traces from the origin to origin + velocity x the time left; a
// start in solid zeroes the velocity and ends it (floor and wall); any distance travelled moves
// the origin and forgets the planes collected; a full run ends it. Each plane hit is a floor
// (normal z >= 0.7), a wall (z exactly 0) or other, its solid is touched, and with 5 planes
// collected the velocity is zeroed. The new velocity is the slide's starting velocity clipped
// against the first collected plane whose result does not point into another; with none and
// exactly two planes, it runs along their crease; otherwise it stops. A new velocity against the
// starting one stops it (no jitter in corners). A timed state (a water jump) keeps its starting
// velocity through the slide. Gravity acts before the slide.
//
// STEP-SLIDE: slide; if a plane was hit, also try the move raised by the step height (18; in the
// air under `kCollideAirLedge` only after a wall, and only as high as keeps the climb under 18
// above the ground found below), slide there and come back down; keep whichever went further
// across, the raised one taking the plain one's vertical speed. An air ledge costs 1% of the
// horizontal speed per unit climbed. The ground, water, flight and a ladder step; the air only
// slides unless a switch says otherwise (`kCollideAirStep`: the whole step, as on the ground).
//
// THE GROUND: a trace one unit down that hits a plane with normal z >= 0.7, never while rising
// faster than 180; a player who may be set down is put where that trace ended. Under
// `kCollideKeepGround` a player in the air is not asked (a slide's floor is the ground).
//
// `clip_velocity`: v - n (v . n) f, each component strictly within 0.1 of zero set to zero.
//
// THE CLASSIC MOVE'S SIDE (`Mover`, `carry`, `hand_over`): the move's state handed to the set it
// runs over (`MoveSettings::collision`, Quake's own when null) and the answer written back.
//
// ge:summary Quake's collision set (slide, step, ground) and the classic move's side of the seam
// ge:keywords slide slide-move step-slide stairs step-height clip clip_velocity crease bump
// ge:keywords blocked floor wall airstep slide_move step_slide_move collision-set q1_collision
// ge:keywords carry hand_over find-ground set-down
// ge:skill shooter
// ge:test tests/shooter_slide_test.cpp tests/shooter_pmove_test.cpp
#pragma once

#include "shooter/brush_hull.hpp"
#include "shooter/collision_sets.hpp"
#include "shooter/pmove.hpp"
#include "shooter/slide_legs.hpp"

namespace ge::shooter {

// The move in progress, shared by the steps of pmove.cpp and the seam here.
struct Mover {
  MoveState& s;
  const MoveSettings& set;
  const MoveWorld& world;
  TouchList& touches;
  float dt = 0;
  // The last floor a slide hit (pm_pground's landing reads it): its solid and its plane.
  int floor_ent = -1;
  Vec3f floor_normal{};
  bool ladder = false;       // on a version 38 map's ladder this command (shooter/ladder.hpp)
  bool brush_world = false;  // the world is a map of brushes (the slide's same-plane switch)
  CollideBody body{};        // the box as the collision set sees it
  // The box traced (the body's standing or crouched one: shooter/body_boxes.hpp), the move's own
  // unless a game's body says otherwise.
  Vec3f mins = kPlayerMins, maxs = kPlayerMaxs;
};

// The set the move runs over: the one its settings name, or Quake's own.
const CollisionSet& collision_of(const Mover& m);
// The box as the set is to see it now: the state's origin and velocity, the command's seconds,
// the fall gravity adds over it, a water jump as the timed state, and the switches (the server's
// own on Quake's set, the set's on another's).
CollideBody& hand_over(Mover& m);
// Carries the box for the command through `medium`, gravity acting when `falling`; the state's
// origin and velocity moved, the floor a slide met kept. Returns the kBlocked* bits of the planes
// the plain slide hit.
int carry(Mover& m, CollideMedium medium, bool falling);

// Quake's own slide and step-slide on the move's state, whatever set its settings name.
// Returns the kBlocked* bits of the planes hit.
int slide_move(Mover& m);
// Returns the first slide's kBlocked* bits.
int step_slide_move(Mover& m, bool in_air);

}  // namespace ge::shooter
