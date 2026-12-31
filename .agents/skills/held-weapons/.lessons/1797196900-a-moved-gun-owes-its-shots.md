---
title: A drawn weapon owes the player's own shots a start at its muzzle; nudge the picture, never the shot
date: 2026-12-13
scope: games/shooters_edge/client/held/own_shots.cpp, games/shooters_edge/view/hand.cpp, games/shooters_edge/games/q3/client/q3_things.cpp
concepts: [held-weapon, viewmodel-offset, own-shots, muzzle, missile, rail, quake3, quality-table]
---

`r_viewmodel_x`/`y`/`z` move only the drawn weapon, so the player's own missiles and lines still
left the eye's line. The fix draws each own shot shifted by the gun's offset (through the gun's
lens, `gun_shift_units`) and fades that shift over the first few hundred units (`own_shot_at`);
the server's origins and hits never change, so demos and other players stay right. Quake III
Arena's drawer is apart from the shared fx step: it reads the same `ViewSettings` through
`ThingsFrame::fx->held`. A new cvar row in `menu/quality.cpp` must be registered in every test
console that checks the table (`shooters_edge_quality_test`, `shooters_edge_enhance_module_test`
call `add_view_cvars` for the weapon's rows). 12-19: the modern look takes every own shot to the
muzzle the hand DREW (`own_shots_muzzle` from `hand_fx`, one frame behind since the fx step runs
before the hand; Quake III Arena's from its view weapon's `tag_flash`), square to the view, so a
centred or right-held gun at the default place owes the same; a shot more than 48 units off the
muzzle is not his. A lab that films shots calls `own_shots_muzzle` after `step_held` itself. The se-client lab takes `--held="..."` to set the
weapon's cvars, and `--fire=1 --fire-after=0 --fire-film=10` films the shot leaving the muzzle.
