---
title: A line that hangs on a map's marks is tried on a shipped map, in both windows, before it is called done
date: 2026-12-23
scope: games/shooters_edge/rtcw/client/rtcw_grounds.cpp, games/shooters_edge/rtcw/hud/rtcw_match_hud.cpp
concepts: [objective, grounds, contents, entity, fixture-map, near, box, strip]
---

"You are near ..." passed its tests and never showed in the game: the fixture map's brushes had a
contents bit the shipped maps never set. Count the marks on every shipped map first (here: none), and
take the fixture's values from one. The side-by-side at the same spot then found the box black where
the original's is blue, and 8 units low.
