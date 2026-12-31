---
title: A skeletal body's feet are found by giving find_feet its bones as points
date: 2026-12-30
scope: kits/morph, games/shooters_edge/games/rtcw/defs
concepts: [feet, bones, find-feet, skeletal, footfall]
---

`find_feet` wants points over frames, not a mesh. A skeletal file's bone origins in about 240 frames
taken across it are enough, cost 3 ms a figure, and need no table of bone names (each body names and
orders them its own way). Check on every body file, not one: a floating figure rightly has none.
And "stands on a floor" is not the map cell under the soles in a version 46 or 47 map: terrain,
patches and detail brushes leave the cell empty.
