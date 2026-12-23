---
date: 2026-12-23
title: A weapon drawn flat grey is a material script read by the wrong game's rules
scope: games/shooters_edge/classic/held_parts.cpp
concepts: [materials, shader-scripts, material-rules, grey, held-weapon, remix, se-client]
---
A third-family weapon shown in another game had its textured parts right and two scripted parts flat grey.
The book held no such material: scripts of the compressed kind's game must be opened with
`MaterialRules::rtcw_single` (`joined_material_options`), since the default reader refuses their words and then
loses names after them. For the picture: `labs se-client --hand=1` (without it no weapon is drawn), and
`--cvars="r_living 0"` in a debug build (the living light alone takes many minutes a map).
