---
type: Added
title: secli hotspots reads recorded games into each map's hot spot file
---

`secli hotspots build <recordings or folders>` reads matches of any format the demo player opens and writes one `<map>.hot` file a map: where players dealt and took damage, got kills and died (lava, slime and water named), where rocket jumps took off and landed, and how long and how fast players were in each part of the map. With the map in the install it also draws the map from above with the spots merged into circles, camping spots ringed, and a view by time spent. `hotspots draw` draws a file again and `hotspots maps` says which map each recording is of.

A server grows the same files by itself: with `sv_hotspots 1` (and `sv_autorecord`) every finished match is added to `hotspots/<map>.hot` in the game's folder on the server's disk, so its bots learn a map from the games played there. A game on the server core can take each finished recording through `ServerGame::recorded`.
