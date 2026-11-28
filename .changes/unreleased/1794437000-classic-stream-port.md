---
type: Added
title: classic relays can stream a match from our server
---

Shooter's Edge's dedicated server now offers the classic broadcaster's stream port: set `tv_streamport` and a classic relay can connect over TCP and be sent the match live, with its catch-up when it joins and again at every map. `tv_password` asks the relay for a SHA3-512 answer to a challenge (or the plain password), `tv_maxstreams` limits the relays, and `tv_pendingtimeout`, `tv_streamtimeout` and `tv_chat` tune it. Viewers' chat comes back to the players (spectators only unless `tv_chat 1`) and into every stream, and their comings and goings are told to the players. The `se-tv` lab shows the catch-up and the stream's bytes a second.
