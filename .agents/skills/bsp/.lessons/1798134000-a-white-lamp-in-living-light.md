---
title: One white glare under r_living is a lamp learnt far too strong
date: 2026-12-24
scope: kits/bsp/living_lamps.cpp, games/shooters_edge/client/world/world_living.cpp
concepts: [living-light, learn, lamp, glare, learnt]
---

Print `relight::field_lamp` for every lamp once the light is worked out and sort by colour: the
culprit stands thousands of times over the rest (village1: 377 209 against 783), its core and reach as
they came. `Spec::learn` does not change it. Use a release build of `labs` for this: a debug one
takes over twenty minutes a map, a release one under three, and the next run reads the cache.
