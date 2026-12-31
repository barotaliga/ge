---
title: A named sky's white is measured by the lab; summed for a clear day it was up to 14 times too low
date: 2026-12-23
scope: kits/bsp/app/bsp_sky.cpp, kits/bsp/app/sky_moods.cpp, games/shooters_edge/client/world/world_draw.cpp
concepts: [own-light-gain, white-luminance, sky-moods, coloured-fog, lava-glow, exposure, low-sun, q3tourney5]
---

The maps' own glows (lava, slime, coloured fog) are set in cd/m^2 against a night's room and multiplied
by `own_light_gain`, which sums a clear Earth day's light. Under a low sun, a dusty air or a burning
twilight the picture is keyed to the bright side of the sky instead, so q3tourney5's orange fog came out
nearly black under its new sky, while every sky looked right in rooms with no fog.

**The rule:** a new or retuned mood gets its `SkyMood::white` from `gpu-bsp --skies=<name>` (metric
`sky.<name>.white`; the lab fails when the two part by 15 %). No cloud changes it; the sun's height and
the air do. Look at a foggy map (q3tourney5) and a lava one (dm2) before a sky is called done.
