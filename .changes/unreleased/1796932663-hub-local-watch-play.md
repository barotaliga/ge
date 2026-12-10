---
type: Added
title: The local hub watches and plays; make targets for the server, TV node, forward and proxy
---

`make run:hub` now builds the web viewer and player (Emscripten installed once by `tools/emsdk.sh`) and serves them with the game's packs (`HUB_PAKS`), so the hub on your own machine draws live matches and demos in the page and plays maps against bots there; its sample `hub.cfg` runs a master the TV node and forward report to. `make run:server`, `make run:tv`, `make run:forward` and `make run:proxy` (and `make build:<tool>`, `make build:web`) build and start `sesv`, `setv`, `sefwd` and `seproxy` the way that hub finds them.
