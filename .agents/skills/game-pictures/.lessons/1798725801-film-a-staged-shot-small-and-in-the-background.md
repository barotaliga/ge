---
title: Film a staged shot at 640,360 in the background; the weapon lab draws only its pictures with --draw-all=0
date: 2026-12-31
scope: games/shooters_edge/labs/gpu_se_stage_lab.cpp
concepts: [film, explosion, before-and-after, se-weapon-fx, se-stage, draw-all]
---

- A blast before and after one setting: `se-weapon-fx --weapons=rockets --target=1 --draw-all=0
  --before="r_explosions_bend 0"` at `--size=640,360` takes 25 s in the container; with
  `--draw-all=1` at 960,540 it passes six minutes (every frame is drawn, twice).
- `se-stage --film=<mp4>` draws every frame: 2.5 s of Quake take a minute and a half, Quake II and
  III several. Its `q1` stage runs over QuakeWorld's protocol, so one film answers for QuakeWorld.
