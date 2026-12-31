---
title: A swing's frames are the stroke alone, and which hand strikes is measured, not guessed
date: 2026-12-23
scope: games/shooters_edge/games/q1/defs/q1_creature_moves.hpp, games/shooters_edge/games/q2/defs/q2_creature_moves.hpp, games/shooters_edge/client/effects/world_fx_creatures.cpp
concepts: [muzzle, swing, swipe, stroke, wind-up, frames, vertex, model, film, compare]
---

- The rows of a creature's swings were first given an attack's whole run of frames, and the blade
  going back drew a second crescent, folded in a sharp V behind the first. Print the tip's step and
  turn for every frame of the model (the corner nearest the row's point): the stroke is the run of
  long steps that do not turn back, two or three frames, and the frame that hits is in it.
- The corner that moves furthest over the frames that hit is the hand that strikes. Quake II's brain
  and gekk were marked on the other one.
- Compare the old film with the new one number by number before looking: a pair with no frame that
  differs shows an attack that never happened, or a row that no model answers to.
- Quake II's big machines and its iron maiden stand with their origin at their feet: a point above
  the origin for a man is at their knees.
- Quake's own campaign has no module row (`listen_module` is null): code that asks for the running
  game's effects asks `fx_of` with that null and gets the row marked `of_programs`, never `no_fx()`.
- A charge at "what the body holds furthest ahead" jumps to a knee or a foot the moment the gun
  recoils. Name the barrel's corner instead, and check it over every frame of the row. A muzzle's
  place in the game's own numbers counts to the RIGHT; the model's y counts to the left, so its sign
  turns. A wide barrel takes two opposite corners of its mouth, so the glow sits in the bore.
