---
type: Added
title: No server runs until somebody joins
---

With `--scale` a game's port answers server browsers and the server lists with no server running. The first player to join starts one and lands on it, and it ends a minute after the last one leaves. When the machine has no room for another server the player is told so. `scale_keep_warm 1` in `servers/scaling.cfg` keeps one server of each game up instead. An empty server now ends after 60 seconds, not 300 (`scale_close_after`).
