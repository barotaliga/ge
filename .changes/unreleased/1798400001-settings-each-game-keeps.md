---
type: Changed
title: Each game keeps its own demo folders and favourite servers
---

`demo_folders`, `demo_sources`, `sb_servers`, `sb_mode` and `sb_mod` are now each game's own: the demo folders and favourite servers you add while one game is loaded are that game's, and another game never lists them. `cfg_trace demo_folders` says which file each came from. A game built on the engine marks any setting so with `kPerGame`.
