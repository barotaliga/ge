---
title: A moving light given to the living light is matched inside its own reach, or it comes out black
date: 2026-12-31
scope: games/shooters_edge/client/figures/figures_living.cpp, games/shooters_edge/client/world/world_draw_powers.cpp
concepts: [living-light, guest, shadow, powerup, dynamic-light]
---

`guest_of` turns a painted glow (a straight fall to its radius) into a lamp by matching the two at
3 m. A glow whose radius is 3 m or less matches at zero, so it lights nothing and throws no shadow,
with no error: "its light casts no shadow" was really "its light is not there". Match at the nearer
of 3 m and half its reach. A lamp matched far off burns out a wall beside it: a glow off a whole
body (a powerup, its carrier) says how wide it is (`DynamicLight::wide_m`). Judge both at once: a
pillar two metres off, and an item in a niche half a metre from its wall (e1m1's pentagram).
