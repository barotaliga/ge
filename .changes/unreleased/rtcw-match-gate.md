---
type: Added
title: Bans, passwords, lives and idle players in Return to Castle Wolfenstein matches
---

A multiplayer server keeps addresses out (`addip`, `removeip`, `listip`), asks for a password (`g_password`), gives each side its own number of lives, keeps out whoever left to get new ones, removes the idle (`g_inactivity`) and limits how many play at once; the operator moves a player with `forceteam`. Watchers stand where the map says, with nothing in their hands, and the fallen are shown the scores.

Speed, gravity, knockback, falls, reloading and a quicker revival are the operator's to set (`g_speed`, `g_gravity`, `g_knockback`, `dmflags`, `g_fastres`), rounds can meet players where the shooter saw them (`g_antilag`), players can move in fixed steps (`pmove_fixed`), and a match's log is written to a file (`g_log`). Other players move smoothly between the server's frames, and dynamite takes all its harm from walls.
