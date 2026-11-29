---
title: A monster's "sink" is measured against the original game's first frame, not the map file
date: 2026-11-29
scope: games/shooters_edge/
concepts: [monster-placement, start-open-door, drop-to-floor, original, se-original, black-box]
---

The bug round measured e1m3's lift zombies and e2m2's fiend as sinking 79 and 119 units at the
start: their place against the map's entity text. Vanilla Quake, run with its own tools and dumped
at the first frame, has them at the same low z (dropped onto doors made to start open) and ours
matched it within a unit. The first question for any "monster in the wrong place" report is the
original's first dump at the same skill (`scripts/compare.sh`), never the map file.
