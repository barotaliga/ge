---
title: Before you hunt a fault in fire, check whether a livelier setting of ours is on
date: 2026-12-23
scope: games/shooters_edge/labs/original_tour.sh, games/shooters_edge/classic/app/q3_fx_switches.hpp
concepts: [original-tour, classic-mode, fire-speed, flame-pace, struct-default, leak]
---

Every flame in Quake III Arena's first tour differed: `r_fire_speed` is 2.5 there on purpose, and
nothing held it in the classic look. The same number was the struct's own default, so Return to
Castle Wolfenstein's torches ran 2.5 times too fast with no setting to show it (crypt1-6 97.4%
within 4 levels, 100% at the script's pace). A struct both games read keeps the original's value;
the game that wants more says so in its cvar, wrapped in `classic_mode(..., "1")`.
