---
title: A set of floor models bakes without the staging data, a held weapon with it
date: 2026-12-23
scope: games/shooters_edge/content/models/arms, games/shooters_edge/content/models/shots, games/shooters_edge/content/models/view
concepts: [bake, blender, se-view, data, sets, parallel, colour]
---

- `arms/build.py` and `shots/build.py` fail with a `KeyError` on their own name when given `--data`:
  that file describes one held weapon's stage. Bake them with no data, the held ones with it.
- Two bakes at a time beside a compile is the most four cores carry; one takes three minutes alone.
- What a gun lights up has the colour of what flies out of it, in EVERY game it is used in. The
  room clearer was baked blue while its ball is green, and had to be baked again: read the effect
  table before choosing a glow.
