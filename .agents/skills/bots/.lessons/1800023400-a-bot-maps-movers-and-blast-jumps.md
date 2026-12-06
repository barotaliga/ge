---
title: A built bot map's lifts, bobbing platforms and blast jumps come from the map's entities
date: 2026-12-06
scope: games/shooters_edge/q3/server/q3_botmap_movers.cpp
concepts: [bot-map, aas-build, botmap, func-plat, func-bobbing, rocket-jump, blast-jump, m83c]
---

- A blast jump's lift needs a world that answers SOLIDS (the blast's line down, an item's drop):
  the ways' foresight world answers only liquids from the areas, so its `trace` is null and the
  lift would be the plain jump. `q3_botmap_ways` builds a `BrushTracer` world for the movers.
- The goals of a blast jump are read by the item's shared part (`gc::read_item` on the game's
  `GameItems`, `worth_a_blast`), never by a class name: remixed items count, and a game's own
  table comes in through `Q3BotBlastGear` (`q3_bot_blast_gear` for Quake III Arena's).
- No shipped Quake III Arena map has a `func_plat`; lifts are held by the test's high-ledge room.
  q3dm19's twelve bobbing platforms carry from only three in the shipped bot map too: the others
  are too far (192) or too far down (128) from any floor.
- Quick shipped-map checks: dump a kind's ways from `shipped` in the lab with a temporary print,
  then take it out before the commit.
