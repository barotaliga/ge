---
title: A whole campaign is swept by scenario files and our side rerun alone against the kept originals
date: 2026-11-30
scope: .agents/skills/classic-compare/
concepts: [sweep, se-original, original, spawn-physics]
---

A sweep of a whole campaign (one `<map>-start.env` per map, `TIMES=0.1,3`,
`FILTER=monster_`) takes about 5 minutes a map in the debug build, most of it the original's run;
after a fix, rerun only our side (`labs se-original ... --original=build/classic-compare/<name>/original`)
against the original's kept dump, which is unchanged. Footing (`on_ground`) is the field that
regresses first: a drop that moves a monster can still leave it stuck, and the original then
gives it no ground, so set footing after checking where it landed, never from the sweep alone.
