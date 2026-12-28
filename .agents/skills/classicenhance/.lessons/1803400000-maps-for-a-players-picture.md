---
title: Maps for a player's own picture live beside the packs' caches, keyed by its pixels
date: 2026-12-27
scope: games/shooters_edge/classicenhance
concepts: [own-textures, normal-map, height, background, cache-key]
---

- `own_maps.hpp` reads bumps and roughness off a large picture by the engine's reader at 128 on its
  long side (reading it whole costs 30 s and finds nothing more), then lays the picture's own fine
  marks over the height. It is never drawn larger.
- `<cache root>/own-textures/<version>-<w>x<h>-<hash>.png`: a changed picture is another file, and no
  pack's stage counts it. Raise the version when the reading changes.
- A lab waits for them (`client::own_maps_at_once(true)`); the window makes them beside the game and
  asks for a reload when done. A picture taken without that shows flat walls and proves nothing.
