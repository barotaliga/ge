---
type: Added
title: secli settings import writes a classic config in our names
---

`secli settings import autoexec.cfg --fs_basegame=q2` reads a config written for Quake, QuakeWorld or Quake II and writes it back in Shooter's Edge's names: each game's own spelling of a setting becomes the setting's name, with its value translated where the game counts it differently, and every other line stays as written. It prints the result, or saves it with `--write=<file>` and lists what it renamed. Classic configs still run as they are, so importing is only for a player who wants one config in one set of names. Scripts can also read the match's clock: `time_left` (seconds of the time limit left) and `warmup` (1 while the server stands by or counts down).
