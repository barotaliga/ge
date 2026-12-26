---
title: A motion of the view is filmed off a recording, and measured, before it is called working
date: 2026-12-26
scope: games/shooters_edge/labs
concepts: [se-stage, demovideo, v-jolt, before-and-after, god-mode, r-scale]
---

- `se-stage --stand=1 --keep=<file>` leaves the hit player's recording; `se +set vid_classic 0
  +set r_quality 10 +set <setting> <n> -demovideo <file> <out>.mp4 --from --seconds` films it at each
  strength. Without `r_quality 10` a machine with no GPU draws a quarter of the size and enlarges it.
- Two films alike to the pixel (`ffmpeg -lavfi psnr`: `inf`) mean the setting does nothing. That is how
  a view that never moved was found with every test passing.
- Quake II draws a player in god mode in a white shell: `r_powershells 0` for a film.
- A Quake III server drops typed lines past one a second (`StageHooks::word_gap`).
