---
type: Added
title: hub.cfg sets the hub, and the hub shows this machine's matches and recordings by default
---

The hub reads its settings from `hub.cfg` (every flag is a `hub_` setting there; a flag still wins). `hub_games` limits the servers and demos shown to the games named, `hub_servers` asks servers by hand with no master (`local`, the default: the game's own ports on this machine), and `hub_demos` takes recordings from folders where they lie (`local`, the default: the game's data folder). `make run:hub` runs Shooter's Edge's hub on this machine at http://localhost:28080/. A server's own recordings now say which game their match is of, so the hub files them under it.
