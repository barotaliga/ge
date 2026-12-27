---
title: A light that lasts a frame needs its shadow on that frame, and a thing drawn apart needs one at all
date: 2026-12-26
scope: games/shooters_edge/client
concepts: [living-light, muzzle-flash, shadow, relight-figure, carry-body, se-stage]
---

- A figure casts only from the lamps its `BodyLight` names. `carry_body` lets a new one in over
  frames and only when a place is free, so with four lamps about a gun's flash was over before it was
  named: a guest is now named at once (`meets_moment`).
- A lamp inside a figure's round casts nothing. The round of a box's corners is a fifth too wide for
  a man holding a gun out, which is where flashes are: hand `living_figure` his true reach.
- A game that draws its things as meshes (`ThingsDrawn`) is no figure of the living light until
  `world_draw_shades.cpp` stands them there. Ask of every such game what it casts.
- To see such a shadow: `labs se-stage --turn=0.3` with two bodies, the same with
  `--cvars="r_shadows_live 0"`, and the two subtracted. A flash is one frame long: ask for 0.02 to
  0.06 s after the turn.
