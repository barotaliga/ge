---
title: Tune the sky's light at run time; a sky changed at load works the whole light out again
date: 2026-12-24
scope: kits/brush/app/bsp_living.cpp, kits/brush/living_lamps.cpp, games/shooters_edge/client/world_living.cpp
concepts: [sky-dome, living-sky, sky-on-map, living-key, dm3-yard, mood-gain]
---

The dome is part of `living_key`, so another `r_skies_pick` or another `LivingLook::sky` at load is
another light: 6 to 16 minutes a map in the debug build. To try a strength, override
`Options::living_sky` alone (a throwaway environment variable in `step_living`) and draw again from
the kept field: a minute a picture.
A yard with walls sees a small part of its sky, so a strength right for open ground leaves it at half
the light its lamps gave: judge by dm3's yard, not by level ground.
In 38 and 46 maps the gain holds a place to its lightmap: at build strength the sky changes nothing
there, only what it gives beyond the lightmap shows.
