---
type: Added
title: Recordings keep the weapon in hand and the weapon fired, command by command
---

A replay file's commands track now holds, for each command, the weapon in the player's hands as it ran and the weapon it fired, with the weapons named in the header. `replay inputs` lists each player's shots by weapon and writes `weapon` and `fired` columns with `--out`. Recordings made before still read, with no weapons.
