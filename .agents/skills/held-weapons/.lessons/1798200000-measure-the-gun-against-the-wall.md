---
title: Judge the gun's light by its brightness beside the wall's, in a black room and a lit one
date: 2026-12-23
scope: games/shooters_edge/client/held/world_held.cpp, held_light.hpp, games/shooters_edge/client/world/world_draw.cpp
concepts: [held-light, painted-light, linear, display-values, living-light, knee, dark-room, viewmodel]
---

A gun looks lit in any one picture; the fault shows only across rooms. Draw the same gun at eight
spots of a real map with `se-client --hand=1 --views=...` under `r_living 0` and `1`, and compare
the mean grey of the gun with the walls' beside it. The painted light multiplies display values and
the gun's shading is linear, so the same share of light is far brighter on the gun:
`held_as_walls` translates it. In the living light look at the material limit (`most`) first: when
rooms throw more light than it, every room gives the same gun.

`--hand=1` draws the gun on both sides, so `r_viewmodel 0` in `--before` does not make a gunless
picture: find the gun's pixels by comparing a build before the change with one after.
