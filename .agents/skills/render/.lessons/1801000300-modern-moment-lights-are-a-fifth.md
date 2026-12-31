---
title: The modern look draws every moment light at r_fx_lights (a fifth) of the classic's; boost a group, never the default
date: 2026-12-19
scope: games/shooters_edge/client/effects/world_fx_lights.cpp, games/shooters_edge/app/effects.hpp
concepts: [muzzle-flash, moment-light, fx-lights, dynamic-strength, boost, light-group, coloured-light, grey-light]
---

A muzzle flash that "does not light the room" in the default look is `Options::dynamic_strength`
(r_fx_lights, 0.2) scaling it, not a missing light. A light's `boost` multiplies in BOTH looks'
prepare paths, so a group boosted for the modern look (`drawn_lights`: kLightMuzzle by
kMuzzleBoost, kLightExplosion by kExplosionBoost) is boosted only there, in `world_draw`, or the classic look's pixel match moves.
The modern look's display values show a light's gain about twice as bright on a near wall as its
number says: a boost of 7 (1.4 times the classic flash by the numbers) blew a wall a step away to
white; 4 lands a little over the classic look's picture. Measure the boost with `se-client
--hand=1 --fire=1 --fire-after=1 --fire-film=2` (the lit flash comes only with the film's hand)
and the old strength emulated by `r_fx_lights` divided by the boost, against the classic look.

- Grey light (`r_colored_lights 0`) is the brightest channel, as the software renderers drew it;
  luminance dimmed Quake's warm flash and broke the soft look's pixel match.
- In Quake III's modern look a wall lit warm comes out greyer AND dimmer in red with grey light
  although `r_lightmap 1` shows the light alone keeping its red level exactly: something past the
  lightmap in the materials' modern compose is not a plain product. Not chased (12-19).
- A warm light's hue must be told as it is SEEN: `as_light` (client/figures/figures_living.cpp) squares the
  channels' ratios, so an orange told as light comes out red, and only a red wall shows it (12-26:
  an explosion raised a grey floor by 17 of 255 in red and nothing else).
- A light that is seated but lights NOTHING stands inside a wall: print what `seat_guests` is given
  and the blast's normal. A curved patch has no solid at its back, so a line out of it meets it.
