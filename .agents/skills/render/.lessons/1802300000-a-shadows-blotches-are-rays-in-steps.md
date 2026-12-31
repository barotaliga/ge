---
title: Blotches in a moving lamp's shadow are its rays' steps, and light at a wall's foot is a point inside the wall
date: 2026-12-31
scope: engine/render, engine/relight
concepts: [living-light, guest-lamp, penumbra, blotches, light-leak, soft-edge]
---

- Eight rays a point give eight steps, and `relight_smooth` doubles the contrast of the dark ones. A
  random turn of the rays makes blotches of it, a fixed set makes waves: only mixing neighbours in a
  wide edge (`evened`) took them away.
- A lattice point past a face's rim lies inside the wall. A ray stops its lamp's radius short, so from
  there a lamp close to the wall's other side is seen: such points ask nothing (`TilePoints::moved`).
- Measure it with `tests/relight_wall.hpp`: `wall_light` at a row of places. The first call after a
  lamp appears needs about 24 frames, until its bounce has settled.
