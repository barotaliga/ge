---
title: A rules' frame is cache misses, so rank its walks by them and list what each looks for
date: 2026-12-26
scope: games/shooters_edge/games/q2/server
concepts: [cache-misses, entities, callgrind, lists]
---

By instructions no part of Quake II's frame stood out. `valgrind --tool=callgrind --cache-sim=yes`
sorted by `D1mr` did: a dozen walks over 1,200 wide entities, each for the few of one kind. A list
made when a counted field changed (`Watched<T, count>`) took a third off; caching the lookup's
answer alone would have left the misses. Keep the check that remakes the list at every ask in the
debug build: it names a field written behind the counter's back.

Time against the original by the second of play, not by the frame: the two run different rates.
Before timing, look for a leftover headless original (`pgrep -a quake`): one of mine doubled a run.
