---
type: Changed
title: Entities reach Shooter's Edge players on the native protocol's snapshots
---

On a QuakeWorld server, a Shooter's Edge player who joined through the native protocol now gets the world's entities as the engine's replication snapshots in place of the classic packet entities. The native protocol's version is 2. Replication's snapshot header is 7 bytes instead of 19, and the tunnel can carry a game's own node channels beside its datagrams.
