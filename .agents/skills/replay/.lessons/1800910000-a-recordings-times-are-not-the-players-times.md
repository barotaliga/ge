---
title: A recording's frame times are not when its players moved; steady the clock and read each player's time from his velocity
date: 2026-12-04
scope: games/shooters_edge/client, games/shooters_edge/labs
concepts: [demo, lerp, steady-clock, own-clock, time-stamp, jitter, judder, velocity, client-recording, se-demo-smooth]
---

A client recording at 68 frames a second still ticked after the curve. The places were fine: a
dump of every player state with its velocity showed each frame moving a player by exactly one
13 ms command while the frames' stamps read 11.7 and 15.6 ms by turns (a float, hours into the
server's day: a 4 ms grid), and now and then a frame held two commands or none. So the fault was
in the times, and two things fixed it: a slow-following clock over the stamps, and per player the
time he had really moved, the way he went along his velocity over its speed.

What did not work, measured first in a script over the dump (minutes) rather than in the engine
(a ten-minute link each try): the server's msec byte as the state's age (quantised to its own
frames, made it worse), and an own clock left free to drift (it left the four frames held and the
picture clamped; eased back by 0.85 a frame and held under 16 ms it stays inside them).

The lab's "others" mixed players with shots: a nail's first frame is a big change of step, and the
"worst tick" of 11 units was mostly that. Count the kinds apart before chasing a number.
