---
title: A bot map is held to its map file's checksum; build and keep one where it does not fit
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap.cpp
concepts: [bot-map, aas-build, botmap, map-checksum, md4, cache, map-start, m83c, se-q3-botmap]
---

- A shipped bot map names `md4_word` of the whole map file; every shipped map's agrees
  (`se-q3-botmap`'s `shipped.fits-map-file`). Check that metric before trusting any checksum rule.
- What a match plays is always the bot map's bytes read back, so one built now and the same one
  kept from before are one map. Raise `kQ3BotMapRecipe` in any change that builds other bot maps,
  or players keep the old ones.
- Never print a measured time in a server line: the labs' digests take the printed lines.
