---
title: A watched player's run plays back only by the clock and the rules his match ran by
date: 2027-01-01
scope: games/shooters_edge/client/demos/watched_moments.cpp
concepts: [controls_record, watched-player, broadcast-clock, tick-length, spawn-pads, start-speed, doors]
---

Every large miss while recording watched players was one of four, none of them in the key fitting:
commands paired with the wrong frame (a stream's first part starts the demo's clock at 0: shift by
`BroadcastClock`), a speed of 0 taken as told when the source tells none (`knows_speed`), rules that
leave solids out (Quake II's spawn pads stand only in deathmatch), and a move of another step (Quake
alone runs the original move at 1/72 s, so the worked-out picture must be that long: `picture()`).
To find which, line the file's `player` lines up with the positions of the run played back: a miss
from the first step is the clock or the speed, a stop at a straight line is a door or a pad.
Three windows at once in a debug build stall past a second, which reads as "time was skipped".
