---
title: A long drop is aimed onto its floor, not at its edge
date: 2026-12-09
scope: games/shooters_edge/q3/server/q3_botmap_ways.cpp
concepts: [bot-map, aas-build, walk-off-ledge, lava, harm-margin, se-q3-botmap, m83c]
---
A drop's landing is the nearest point of the lower floor's rim, so its foreseen landing sits on the
very edge. The harm check (a fifth slower, a quarter faster) then burns every long drop over lava:
a fifth of a 150-unit throw is 30 units short. Aiming the drop 64 units onto the floor fixes it
(`kLandIn`). Letting the foresight steer in the air like the bot does was tried first: it let 30%
more drops through on q3dm9 and quadrupled its deaths in the void, because the steering helps the
foresight more than it helps the bot.

Also: `se-q3-brain` rejects a written bot map whose checksum is not its map file's, and builds
its own at map start without failing ("is not used" in the digest). Read the digest before
trusting a sweep of written bot maps, and build them with the same `--files` the match loads
(pak2 holds a newer q3dm9).
