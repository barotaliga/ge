---
title: A timedemo's demo frame is not the same picture in two builds of different speed
date: 2026-12-22
scope: games/shooters_edge/labs/gpu_se_timedemo_lab.cpp
concepts: [timedemo, stills, pictures, wall-clock, explosions, before-after]
---

`se-timedemo` hands the effects the wall clock (`t` since the first frame), so in a faster build the
same demo frame comes earlier in an explosion's life: its fire is drawn where the slower build's
shows smoke. Two runs of one build agree and two builds do not, which reads as a changed picture. To
tell them apart, slow the new build down (a wasted loop) and see its picture move to the old one's.
Judge a change by stills (`se-client`, `se-q3-world --diff`), never by the timedemo's pictures.
