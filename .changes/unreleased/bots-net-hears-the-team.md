---
type: Added
title: The bots' trained net hears its team's messages
---

What teammates last said in team chat (a status with health, armour, weapon and ammo; a call for help or an enemy seen; an item's timer; the team's plan) is now part of what the trained bot net sees, read from the team lines in client recordings and from what a bot hears in a game. Measured on the first recordings, it does not make the net's movement any closer to people's, so training leaves it out unless `--match` is given; it is there for the coming strategy and where-to-go decisions. Nets trained on the earlier view must be trained again.
