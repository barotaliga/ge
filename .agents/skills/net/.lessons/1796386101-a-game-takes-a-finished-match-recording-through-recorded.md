---
title: What a game keeps from each recorded match hangs on ServerGame::recorded, and its switch is a game rule the mod must not be handed
date: 2026-12-04
scope: engine/server/main.cpp, games/shooters_edge/client/demos/hot_append.hpp
concepts: [autorecord, server-game, game-rule, hotspots]
---

The dedicated process closes a match's file in `match_done` (engine/server/main.cpp) and then calls
`ServerGame::recorded(game, config, path)`, before `series_keep` may move the file into a series.
A game's switch for such work (`sv_hotspots`) is a `GameRule`, read at the call from
`config.rules`, so it needs no state. Each classic game hands its unknown rules to its mod as
console lines: add the rule to the list the mod never sees (QuakeWorld: `endpoint_rules`; Quake II:
the skip beside `is_remix_rule` in both the native and the built-in path), or the mod gets a
setting it does not know.
