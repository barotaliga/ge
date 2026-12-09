---
type: Added
title: Quake III Arena bots play maps with no bot map, or an out-of-date one
---

When a map starts and its bot map is missing or was made from another version of the map, a bot map is built from the map file (a few seconds on a large map) and kept in the game's folder under `botmaps/`, so the next start takes the kept one at once. A bot map made from the map file as it is, as every shipped one is, is taken as before.
