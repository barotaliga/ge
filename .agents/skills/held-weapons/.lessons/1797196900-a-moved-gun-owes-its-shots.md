---
title: A weapon the player moves owes its shots a start at its muzzle; nudge the picture, never the shot
date: 2026-12-13
scope: games/shooters_edge/client/own_shots.cpp, games/shooters_edge/view/hand.cpp, games/shooters_edge/q3/client/q3_things.cpp
concepts: [held-weapon, viewmodel-offset, own-shots, muzzle, missile, rail, quake3, quality-table]
---

`r_viewmodel_x`/`y`/`z` move only the drawn weapon, so the player's own missiles and lines still
left the eye's line. The fix draws each own shot shifted by the gun's offset (through the gun's
lens, `gun_shift_units`) and fades that shift over the first few hundred units (`own_shot_at`);
the server's origins and hits never change, so demos and other players stay right. Quake III
Arena's drawer is apart from the shared fx step: it reads the same `ViewSettings` through
`ThingsFrame::fx->held`. A new cvar row in `menu/quality.cpp` must be registered in every test
console that checks the table (`shooters_edge_quality_test`, `shooters_edge_enhance_module_test`
call `add_view_cvars` for the weapon's rows). The se-client lab takes `--held="..."` to set the
weapon's cvars, and `--fire=1 --fire-after=0 --fire-film=10` films the shot leaving the muzzle.
