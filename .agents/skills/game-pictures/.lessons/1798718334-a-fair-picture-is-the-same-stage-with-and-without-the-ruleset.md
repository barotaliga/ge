---
title: Whether a ruleset gives a player away is one stage drawn twice, with and without --ruleset
date: 2026-12-31
scope: games/shooters_edge/labs/gpu_se_stage_lab.cpp
concepts: [ruleset, smackdown, mirror, shadow, se-stage]
---

`se-stage ... --ruleset=smackdown` draws the staged moment under a ruleset's locks. A picture under
the ruleset alone proves nothing: first find a stage where the normal look DOES show the player (dm2
from `2330,-500,50,112,20` with a body at `2205,-250,40,292` mirrors him in the pool), then draw
the same one under the ruleset. Quake's stage gives no powerup to a body by `--type`; carry one in
Quake II or III.
