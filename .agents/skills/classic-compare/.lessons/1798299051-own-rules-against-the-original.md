---
title: Hold our own campaign rules to the original with --rules=own
date: 2026-12-26
scope: games/shooters_edge/q1/server, games/shooters_edge/labs/gpu_se_original_lab.cpp
concepts: se-original rules-own remixed campaign walk_steps stride teleport
---

A run on the pack's own program says nothing about a remixed campaign, which plays by our C++ rules.
`labs se-original --rules=own --game=<id1> --map=<m> --original=<dir>` stages those; it showed closets
emptied at the map's start and monsters walking at a wrong even pace, which the pack's program hid.
To measure a stride, dump entities every 0.1 s and take the most common move per model frame.
