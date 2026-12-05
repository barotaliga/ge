---
title: Line a recording's commands up with its frames by each player's own command time, and know what the rules move
date: 2026-12-05
scope: games/shooters_edge/q3/net/q3_command_replay.cpp, games/shooters_edge/labs/se_inputs_lab.cpp
concepts: [commands-track, replay-inputs, keyframe, through-the-move, moved-by-rules, knockback, trainer]
---

Running a recording's commands again through the move, the commands chunk's time is the core's
frame (200 a second) while Quake III Arena's state carries the rules' own clock: grouping commands
by chunk time ran bursts ahead of the frame that shows them. Run the track in order until the next
command's player already stands at the time the frame has him (`command_time`); that keeps the
server's order (the others' bodies in the way) and every frame lands to the bit.

What the commands cannot say must be told apart, or a replay drifts and the check lies: a hit's
push marks the move (`kQ3MfTimeKnockback`) for at most 50 ms, which a burst of commands runs out
inside one core frame, and the damage is told only at the rules' next frame (20 a second). The
health the hit took shows at once; a speed with a part of a unit is a push after the last move
(the move leaves speeds whole). A lab whose map has no brushes (the drawing fixture written as 46)
lets everyone fall forever, so a replay "lands" without ever touching a floor: give the lab a
walled hall of brushes.
