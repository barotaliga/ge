---
title: A shimmer of single texels all over the frame is the eye's place, a fraction of a unit off
date: 2026-12-02
scope: .agents/skills/classic-compare/, games/shooters_edge/labs/gpu_se_original_lab.cpp, games/shooters_edge/client/present.cpp
concepts: [pixel-match, eye, vieworg, moire, texel-edges, wire-quantisation, state-json]
---

When the difference picture shows lone pixels sprinkled evenly over floors and walls (3 to 15% of
the frame), or curved moire bands on a floor, the two eyes stand a fraction of a unit apart: no
light or mip is wrong. Compare the original's `state.json` `eye` with its `origin`: Quake's eye
is the origin as its wire carried it (eighths of a unit, cut toward 0) plus the view height plus
a 32nd on every axis; Quake II's the origin plus the view offset plus a 16th. Ours adds the same
nudge (`PlayerState::eye_nudge`) and the lab stands Quake's player on the wire's eighths. This
one cause held every map 2 to 9 points under its score for days while spans and mips were
suspected first: check the eye's place to the 64th before anything else. Also pass `--out` to
`scripts/original.sh` as an absolute path (a relative one lands in the original's checkout), and
`libglu1-mesa-dev` must be installed before `setup.sh` builds Quake.
