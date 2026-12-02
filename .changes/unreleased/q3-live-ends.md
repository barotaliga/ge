---
type: Added
title: Quake III Arena's server end and client end hold a session
---

The game's protocol 68 has its two live ends: the challenge and connect handshake, the game state, snapshots as deltas from what a client acknowledged, commands both ways until acknowledged, moves read by the server, a new level, a reconnect, a kick. They hold a session through every simulated network from a LAN to a phone on a train with every snapshot checked (the `se-q3-net` lab) and read datagrams measured from the original program. The window and the dedicated server are not wired to them yet.
