---
title: A liquid is judged on a real, dark map with a thing in it, not in the lab's sunny pit
date: 2026-12-22
scope: engine/render/slime.wgsl, engine/render/slime_air.wgsl, engine/render/wgsl/liquid_light.wgsl
concepts: [slime, mirror, veil, nan, ggx, pow, bloom, grain, crater, froth]
---

The acid looked right in `gpu-slime`'s pit and wrong at once in the maps players know. What only the
maps showed:

- **A grey veil.** With no sky and nothing on the screen to reflect, the made-up room (`room_mirror`)
  was brighter than the walls round it. A dark hall's liquid mirrors the dark: keep the fallback under
  the walls' own light.
- **A white ball for single frames, always at one pixel.** `pow(1 - dot, 5)` is not a number when the
  dot rounds to over 1, which happens at the one pixel that looks straight down the light's line.
  Zero times it is still not a number, `min(c, 60000)` makes it 60000 and the bloom a ball. Clamp a
  dot on both sides before a power, and skip a light that is dark.
- **A hole to the floor.** Shallow pools are 20 cm deep. A crater's slope tells its depth, so the
  surface itself is drawn no deeper than `kDeepest`.
- **Grain in the gas.** A frame at full size has no temporal pass. Give every pixel the same places
  along the ray; exact stretches have no joints to hide.
- **Froth as cobblestones.** Fat bubbles over the whole reaction read as stone. Few fat ones, many
  fine ones, the slime showing between.
