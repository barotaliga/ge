---
title: A guest's map is loaded through load_remixed_map, by labs too
date: 2026-12-24
scope: games/shooters_edge/client/remix_entities.cpp
concepts: [remix, from-game, load-remixed-map, load-named-map, white-square, lab]
---

`load_named_map` over the remix's joined files finds the map but leaves `from_game` empty, so its scripts are read by the played
game's rules: a material with a word those rules lack is refused and drawn as the grey square with a white rim. Pass the played
game's OWN files and the remix to `load_remixed_map`; its joined files are for everything else.
