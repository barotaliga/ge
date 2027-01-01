---
type: Added
title: No server runs until somebody joins
---

With `--scale` a game's port answers server browsers and the server lists with no server running. The first player to join starts one and lands on it, and it ends a minute after the last one leaves. When the machine has no room for another server the player is told so. `scale_keep_warm 1` in `servers/scaling.cfg` keeps one server of each game up instead. An empty server now ends after 60 seconds, not 300 (`scale_close_after`). A game's scope there can also ask for a TV on each of its servers (`scale_tv_ports`, `scale_tv_web_ports`), a forwarder (`scale_forward_port`) and a proxy (`scale_proxy_port`). The hub runs beside them, its page on port 28080, unless `scale_hub 0` says not.
