---
title: On a version 46 map the classic picture draws none of the shared effects
date: 2026-12-25
scope: games/shooters_edge/q3/client/q3_worn_effects.cpp
concepts: [quality-0, cr-items, sv-wear, specks, effect-models, dynamic-lights]
---

`draw_world` leaves early for a version 46 map in the classic look: the whole frame is its materials' picture, so
`FxFrame::births`, `models` and `lights` are told and stepped but never seen. What another game's weapon leaves there is
added as meshes by `Q3WornEffects`. A film of a hit must name its look too: `se-client --fire-film` shows the modern one
unless `--film-look=classic`, and lent hits and blood reach the lender's drawer in the classic look alone. Asked for by a
session that found the gap (2026-12-25).
