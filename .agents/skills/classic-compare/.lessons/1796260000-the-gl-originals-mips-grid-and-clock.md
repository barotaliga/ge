---
title: The GL originals build their own mips, ripple liquids per vertex on a grid, and Quake's runs on the program's clock
date: 2026-12-02
scope: .agents/skills/classic-compare/, games/shooters_edge/labs/gpu_se_original_lab.cpp, genres/brush/app/
concepts: [gl, mips, box-filter, warp, ripple, grid, realtime, wave-clock, pixel-match, q1, q2]
---

Three things the 3D-card renderers do that the software ones do not, each worth points of
`picture.within4`: (1) they never use the map's own mips: texels are gamma'd, then each level is a
2x2 byte mean of the one above (far walls: Quake start 81 to 98); (2) liquids are cut on a world
grid and rippled at the corners, with each game's own grid, fan and reach (Quake II halves its
sine table at start-up: reach 4, not 8; mine1 77 to 99.99); (3) GLQuake's sky scroll and ripple run
on the host's clock, not the level time, so the lab reads `state.realtime` from the original's
state file (the original's tools must be new enough to write it). `scripts/original.sh` asks for
the GL renderer for Quake II only: for GLQuake run the original's tool yourself with
`--renderer gl` under `xvfb-run` until the script learns it. A sampler-level guess (matching the
rasteriser's mip choice) lowered every score: try the data the original uploads before the way it
samples.
