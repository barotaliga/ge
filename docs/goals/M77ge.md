Status: open
Milestone: **The shared way search falls round a corner**: a drop with one turn in the air, round a wall's end, is found and played
Exit: a level of boxes where the only way down is off an edge, along a wall and round its end onto a floor 40 lower and 24 to the side, found and played by a game's own move; the twelve maps of M77df walked no worse
Labs: `se-way`, before and after

Seen on Return to Castle Wolfenstein's level church (M77fj), described to M77gd as behaviour only: he
steps off along the wall, near (300, 496, 1176), and steers round its end while he falls, onto a floor
at (272, 528, 1136).

Not built in M77gd because it is not a small change to a fall: once he is off the edge he turns only as
fast as his game lets him steer in the air. At a run-like push of 320 units per second squared, 24 to
the side takes 0.39 s, in which he falls 60, more than the 40 he has; he makes it only by the edge
of his body. In Quake's air, which gives 30 at most, he hardly turns at all. So the search has to know
how the body steers in the air (`WayWalker::air_gain` is the start of it), try the flight a tick at a
time with the push turned at the corner, and hand the feet the corner to turn at. Until then a level
that needs it goes without: the search says no way.
