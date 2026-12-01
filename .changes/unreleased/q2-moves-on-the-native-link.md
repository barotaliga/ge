---
type: Changed
title: Quake II's moves travel on Shooter's Edge's own protocol
---

When you join our Quake II server on Shooter's Edge's own protocol, each of your moves now travels with the two before it, so losing a packet or two costs nothing. The server tells your game which move it last ran, and your game predicts from there. A connect whose answer was lost on a poor connection is no longer refused with "No challenge for address."
