---
type: Added
title: A trained bot net picks the weapon to fire with
---

The bots' trained net now answers which weapon to fire with (hold, or one of the eight weapons) instead of a plain attack, and sees what the player carries: the weapons, the ammunition, health and armour. Training reads the weapon fired from a QuakeWorld client recording. A bot with the net at its hands (`sv_botnet`) takes the net's weapon for the place it stands in when that weapon is loaded, then puts the shotgun back in hand once nobody is in sight so a death drops no rocket launcher. Nets trained on the earlier view must be trained again.
