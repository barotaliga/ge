---
type: Added
title: Every game finds servers on a fresh install
---

Quake, QuakeWorld, Quake II and Quake III Arena come with master servers, so JOIN A GAME, `secli servers` and the hub find servers without setting anything up. Your own masters are files in the data folder's `servers/masters`, one each, read by the game, `secli`, the hub, the dedicated server, the TV and the forwarder. The ones in `sb_masters` move there the next time you open JOIN A GAME. A master is only asked for servers unless its file says `announce 1`.
