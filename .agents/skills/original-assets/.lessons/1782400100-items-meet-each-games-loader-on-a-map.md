---
title: Items for three games fail one game at a time, and only on its maps
date: 2026-12-22
scope: games/shooters_edge/content/models/vitals
concepts: [pickup, items, vitals, glow, marks, dark-corner, map-spots, r_item_models, before-side]
---

The armour and health (M126d) passed every sheet in a viewer, then three faults showed on maps only:

- **Quake II's loader lights every skin whole** (its own skins have no glowing colours), so our embers
  read as unlit glass there while they glowed in the other two. `plain_game_skins` leaves ours alone.
  A term in the shader that seems to do nothing: print the draw first, then follow the skin's marks
  from the loader; two guesses at the brightness cost a build each.
- **A health box is lit by its own map's light**, so it is found in a dark corner; a model in its place
  is not until it is given a least light (`ModelKind::least_light`).
- **An item stands on its lowest point**, not on its frame's zero: hold it with a test.

Stage one spot an item in EVERY game before painting the second one. A script that reads the map's
entities and picks clear places to stand saves the hunting.

The lab's "before" side is the game's own look unless told otherwise: pass `--before="r_item_models
<ours>"`, or the builder sees what the wall keeps from them.
