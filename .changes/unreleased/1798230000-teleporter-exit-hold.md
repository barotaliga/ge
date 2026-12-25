---
type: Changed
title: Holding back no longer blocks a teleporter
---

In Quake and QuakeWorld deathmatch on our own rules, a player who has just come out of a teleporter cannot steer back into it for 0.7 seconds, so nobody can hold backward and go round and round while everyone who comes through is telefragged. Moving forward, sideways, jumping and looking around are untouched. Server owners set the time with `pm_teleporthold` (0..2 seconds); `pm_teleporthold 0` is QuakeWorld as it was made. Servers running a mod's own rules keep their own ways unless the owner sets it. Coming out of a teleporter, or spawning, now telefrags only players whose bodies you touch, not someone standing up to half a body away.
