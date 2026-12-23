---
title: Play one script on both servers, then compare what was at rest and what was told, second by second
date: 2026-12-23
scope: games/shooters_edge/rtcw/labs/se_rtcw_interop_lab.cpp, games/shooters_edge/rtcw/server/rtcw_match.cpp
concepts: [se-rtcw-interop, transcript, baselines, spectator, follow, limbo, rcon, original]
---

- `resting` in the lab's script writes every object as the level first told of it, `seen` what the
  player's last snapshot holds. Compare by model, place and kind, never by number: the two programs
  number their things differently.
- Compare the commands sorted within a second for each player; clocks, pings and the order of `cp`
  and `cs` lines are noise. What is left of a minute's play is a few lines to read.
- **A watcher's state is a copy of the one watched**, marks and class with it. A rule that asks a
  player's state whether they are fallen must ask first whether they are in the fight: this fault
  showed only when three clients played and the one watched fell.
- The first client on 127.x can't be voted out on our server, on purpose: vote on another.
- The remote console compares in seconds without any client: send the same `rcon` lines to both.
