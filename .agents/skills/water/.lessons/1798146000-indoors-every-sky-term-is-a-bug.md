---
title: A blue glow on indoor water is a sky term nobody scaled by the room
date: 2026-12-24
scope: engine/render/wgsl/water_light.wgsl, engine/render/wgsl/water_surface.wgsl, engine/render/water_below.wgsl, engine/render/water_underside.wgsl, tests/render_water_test.cpp
concepts: [foam, spray, fog, mirror, sky, view-up, underside, staging, indoor]
---

- **Ask of every term where its light comes from.** `sky_irradiance`, the sky's model behind a missed
  march and a mirror's flat fog were each right outdoors and blue in a hall. Grep them before looking
  for a wrong colour anywhere else.
- **A player's picture is matched first.** The blue edge showed only with the map's own fog key loaded
  (`se-client --loaded=fog ...`); without it both builds looked right.
- **Fog a kept picture by the depth of what it shows**, not by how far the ray that reads it went: a ray
  that misses ends hundreds of metres out, and walls read for it turned to strips of plain fog that
  looked like sky. Look round the same place from just over the water before trusting a new pale strip.
- **A lit foam shows its pattern.** Dim and blue, value noise passed; at the room's light its lattice was
  square holes. Cellular noise (the film between two nearest points) reads as bubbles.
- **Staging a wall in a water test**: clear the depth to it AND the colour. A sky pass draws only where the
  depth is empty, so the last frame's picture stays and hidden and shown look alike. To find a place that
  shows a bug, run a few hundred random stagings through the old shader and the new and keep those that differ.
