---
type: Changed
title: Quake's autoaim is off by default
---

The single-player campaign's autoaim (`sv_aim`) now defaults to 1, no autoaim, so no game on Shooter's Edge helps a player aim unless asked: `sv_aim 0.93` brings back the cone Quake first shipped with. The aim help stays off until a server gives it to one player (`aimhelp <player> on`, or a vote); `cl_aimhelp_turn`'s help now says it only turns the view of a player who has it and never turns it on.
