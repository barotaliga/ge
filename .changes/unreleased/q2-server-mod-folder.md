---
type: Fixed
title: Quake II servers name a mod's folder and keep two clients from one host apart
---

A Quake II server running a mod now names the mod's folder when a client joins, so the client finds
the mod's maps. Two clients on one host that chose the same qport keep their own slots, a hosted
mod's entity made not solid is no longer touched (a carried flag is not taken again every frame),
and each `sebot` program picks its own qports, as a player's client does.
