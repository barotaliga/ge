---
title: Stage what falls over a floor, and run the frames before the kept one
date: 2026-12-04
scope: games/shooters_edge/labs/gpu_se_q3_world_lab.cpp
concepts: [staged-scene, lead-frames, falling-pieces, shells, floor-under, lava, side-on]
---

A thing that is thrown on one frame and seen lying on a later one needs the frames between:
a stage drawn as one frame shows it at its birth and nothing else. And it needs a floor where
it lands: shells thrown ahead of a figure that faced the eye from a ledge fell into the lava
below and were removed, so the picture showed none though the code was right. Turn the figure
side on over open floor, and look for the pieces where their speed and a third of a second
put them before doubting the draw.
