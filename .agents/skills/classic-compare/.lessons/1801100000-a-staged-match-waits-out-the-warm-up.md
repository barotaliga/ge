---
title: "Stage a shot in Wolfenstein's original match after its warm-up restart, god and place set again"
date: 2026-12-23
scope: games/shooters_edge/rtcw/labs/gpu_se_rtcw_level_lab.cpp
concepts: [match, warm-up, restart, agentshot, mounted-gun, burnt-barrel, smoke, scope]
---

`agentshot.py --mp` starts a match in its warm-up, and some 8 s later the level restarts: what was
broken is whole again, god mode is off and the player stands at a spawn. A shot fired before that
leaves nothing in the picture, and one after it kills the player who fires it.

What works, in frames: `--no-god --settle 1250 --cmd "agent_sleep 690 god" --cmd "agent_sleep 700
setpos <x y z p y r>" --cmd "agent_sleep 720 +attack" --cmd "agent_sleep 740 -attack"`, with
`--weapon panzerfaust`. The picture is about 5.5 s after the hit: ours is `se-rtcw-level --break=<class>
--broken-for=5.5 --lead-in=6.5 --seconds=7`, its `--spot` z the player's z in the JSON plus 40.

The night scope: `--weapon knife --cmd "give Snooper Rifle" --cmd "give ammo" --cmd "agent_sleep 60
weapon 13" --cmd "agent_sleep 200 weapalt" --settle 400 --nohud`; ours is `--hand=16`.

After a build started in the background, check that it ended before running the lab: a picture off the
old program sent this session looking for a fault that was not there.
