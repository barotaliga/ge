---
type: Changed
title: Each game keeps its own demo folders
---

`demo_folders` is now each game's own: the folders you add while one game is loaded are that game's, and another game's DEMOS never lists them. `cfg_trace demo_folders` says which file each came from. A game built on the engine marks any setting so with `kPerGame`.
