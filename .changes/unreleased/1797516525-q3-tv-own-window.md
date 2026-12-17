---
type: Added
title: Quake III Arena's TV node watched in our own window
---

`setv +set fs_basegame q3 ... --wire=<udp port>` also broadcasts the match on our own TV wire, so Shooter's Edge's window watches it with `se -tv <host:port>`, through the eyes of any player: `demo_track <slot>` or the track keys change the player. The window reads one of our Quake III Arena servers' own TV port the same way.
