---
title: A game whose specks step through palette entries feeds the pool one-frame specks it steps itself
date: 2026-12-14
scope: games/shooters_edge/app/classic_particles.cpp, games/shooters_edge/client/world/world_draw.cpp, engine/render/particles.wgsl
concepts: [particles, classic-look, ramp, palette, square, fade, one-frame-speck, vid-classic]
---

The pool flies a speck on the GPU from its birth: it fades in over its first tenth and out over
its last third, and a shining speck's colour drifts smoothly toward a grey. A classic speck
does neither: one palette entry at a time, stepped along a ramp, gone at once. Without touching
the engine, the game keeps such specks itself (Shooter's Edge's `app/classic_particles`) and
each frame throws every live one as a still speck born a tenth into a life of `dt / 0.55`: the
pool's step before drawing brings it to 0.65 of its life (fully shown) and the next frame's step
ends it. A paused frame (dt 0) throws nothing: the last frame's specks are still alive, unstepped.

- The pool's square and sharp dot are drawn at 60 % of a speck's opacity: an opacity of 1/0.6
  makes them opaque.
- The square covers the middle 5/8 of the quad, so a quad 1.6 times the wanted side draws it
  exactly (the same factor `classic_specks.hpp` used for the soft dot's area).
- A marked birth carries its classic data in fields a speck never sets at birth (`hops` below 0,
  `accel`); every other look must clear the mark before emitting (`unmark_classic`).
