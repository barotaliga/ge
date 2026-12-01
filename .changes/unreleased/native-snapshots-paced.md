---
type: Fixed
title: Shooter's Edge's own protocol sends less on a slow connection
---

On Shooter's Edge's own protocol, a QuakeWorld server now sends you the world's snapshots at the same pace as the rest of the game's updates, instead of on every server frame. On a poor connection the server sends you about a third fewer bytes, and on a good one nothing changes.
