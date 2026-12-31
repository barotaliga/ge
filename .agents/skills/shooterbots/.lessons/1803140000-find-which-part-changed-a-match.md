---
title: A match changed by moving onto a shared part: put the old way back a part at a time, by a switch
date: 2026-12-23
scope: kits/shooterbots, kits/gen3/bot_ground.hpp, games/shooters_edge/games/rtcw/server/rtcw_match_bots.cpp
concepts: [digest, replaced-code, first-difference, switch, se-rtcw-match]
---

- One scratch build, in a worktree, where an environment variable's bits each put one old way back, run over
  every map that differs, names the cause in minutes. Reading a watched bot's first difference did not: what
  shows is a step to the side, long after the choice behind it.
- Suspect how a clock or a place is reset before how it is compared: `HeldUp::let_go` forgets where ground was
  last gained, and that alone changed three matches of twelve. A `>` that became a `>=` a thousandth of a unit
  higher changed another: hand in the next float up, not a round hair.
- To prove a cause, give the old way that one difference too: it must then play the new match.
- Relinking the `labs` executable with only the one lab's objects took seconds; the full target took minutes.
