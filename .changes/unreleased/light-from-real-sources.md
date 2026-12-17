---
type: Added
title: Maps lit only from real light sources (r_light_sources, r_light_accents)
---

`r_light_sources 2`, the modern look's default, moves each of a map's hidden lights to the lamp, sky window or lava pool it can see, and only those real sources throw shadows; `1` keeps hidden lights soft and shadowless where they stand. `r_light_accents 1` gives bright details such as buttons and runes a small coloured glow of their own. Both are off at quality 0. A classic enhance cache made before needs its lightmaps rebaked.
