---
title: A thing of its own true colours glows in the living light unless it takes a share of it
date: 2026-12-24
scope: games/shooters_edge/client/world/world_draw_casings.cpp, games/shooters_edge/client/world/world_draw_creatures.cpp
concepts: [living-light, spent-case, fullbright, albedo, small-things]
---

The classic maps' floors are painted several times darker than the stuff they show, and the living
light is as much brighter to make up for it. A small thing lit with `living_light_at` as it comes
but coloured as the real thing is (brass, a red hull, blood, acid) reads as fullbright beside them.
Give it a share (0.2 to 0.3 where it lies, up to 0.7 in the air) and read the light with the
floor's normal: with none, the place takes the lamps from all sides, a low wall lamp's most of all.
To see a case lie, use the pump gun and look down: `se-client --weapon=2 --hand=1 --fire=2
--fire-film=90 --fire-frames=1` with the view's pitch at 60; the double gun throws its two behind
the player.
