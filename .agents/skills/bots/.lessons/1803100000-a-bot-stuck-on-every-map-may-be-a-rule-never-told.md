---
title: When bots do the deed and the match goes on, read the map's script before tuning the bots
date: 2026-12-22
scope: games/shooters_edge/games/rtcw/server/rtcw_match_bots.cpp, games/shooters_edge/games/rtcw/server/rtcw_bot_map.cpp, games/shooters_edge/games/rtcw/labs/se_rtcw_match_lab.cpp
concepts: [match, objective, script, lever, gate, bot-map, stuck, gap, area, watch, rounds]
---

- Bots planted at both radars of a map and the match ran to its clock: the rules never told the
  script that a brush was used to pieces. Levers were pulled twenty times and no gate moved: a
  script trigger was not told either. Count what was done (`gone off`) beside what was announced;
  where the two part, the fault is in the rules.
- `--watch=<slot>` of `se-rtcw-match` prints one bot's goal, place and health: a bot in one place, or
  going between two places with its health falling by ten, is a fault that `gave_up` does not show.
- A bot map knows the ground of a gate as a whole: a gate that slides half out of its opening leaves
  a gap the ways do not lead through. Look for the gap by tracing the body beside the wall.
- A trace down off a standing body can start a hair inside the floor: try again from higher before
  saying that there is no ground.
