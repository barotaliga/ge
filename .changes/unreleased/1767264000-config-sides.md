---
type: Added
title: Settings found by game and by who uses them, servers and hubs included
---

`secli settings search` takes `--game=quake2` (or `all`) and `--side=server`, so you find what a server, a hub, the TV, the proxy or a forwarder can be told, and a player sees only what a player can use. `server.cfg`, a port's own file and `hub.cfg` are now listed, shown, traced, tried, saved and changed by the same commands as your own config: `secli settings trace sv_hostname --side=server --port=27501`. `settings set` and `server set` take several settings in one call, `--one-game` changes a shared setting for one game only, and passwords are never printed: an answer says `(set)`.
