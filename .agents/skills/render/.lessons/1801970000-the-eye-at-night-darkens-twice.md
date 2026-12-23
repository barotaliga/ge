---
title: Light told in display units is darkened twice at night unless divided by the eye's white
date: 2026-12-23
scope: engine/render/sky_lamp.hpp, engine/render/morph.wgsl, engine/lab/labs/gpu_sky_lamp_lab.cpp
concepts: [exposure, night, white_luminance, figures, sky-lamp, bright]
---

`white_luminance() * exposure()` is `kWhiteKey` by day only: under a deck and below 14 lx the eye
adapts part of the way, so a surface shaded as `light * white_luminance()` shows far dimmer by
moonlight. A dome from `update_sky_lamp` has the exposure in it, so the world went black at night with
a lit sky over it. Fixing it in one shader (the lab's walls) left the figures, drawn by another, near
black beside lit walls. Divide the one setting both read (`RelightSettings::bright`) by
`SkyLight::white` instead of touching a shader.
