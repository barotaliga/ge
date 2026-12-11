---
type: Added
title: Ray-traced shadows in the modern look (r_raytrace)
---

`r_raytrace 1` finds the modern look's shadows by rays through the map's own faces and the figures, in place of the shadow maps, softened by each light's size (`r_raytrace_rays` rays a light). It runs on every graphics card, the software one included, as plain compute work; it is off by default while it is tuned.
