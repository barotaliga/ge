---
type: Fixed
title: Quake III's single-player bots wear their own figures when they enter
---

On a single-player arena the bots joined the match only when their turn to enter came, seconds after your game had read the level, so it had not loaded their figures and drew each one as the figure it had (Crash on q3dm0 looked like Sarge until you died). Now every bot the arena or a delayed `addbot` asks for connects as the level starts and only enters the world at its time, as the original game does, so its name and figure are read with the level; the announcer still names each one as it enters.
