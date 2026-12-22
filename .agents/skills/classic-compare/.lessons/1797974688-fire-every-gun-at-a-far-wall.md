---
title: Fire every gun at a far wall in both programs before calling a game's weapons done
date: 2026-12-22
scope: games/shooters_edge/rtcw/labs/rtcw_weapons_lab.cpp, games/shooters_edge/rtcw/server/rtcw_game_arms.cpp
concepts: [weapon, spread, rate, measure, agent-ents, impact, rtcw-weapons]
---

Dump `tempEntity` and the player's state every 50 ms while the trigger is held 4.5 s, and turn each
impact into its angle from that moment's eye. Rounds, gaps and rms spread then compare in a table,
and a fault common to all guns (a shot spread by its own kick) shows at once though each function's
tests pass. Stand the original's player on the ground at `getpos`'s own height: in the air a match's
spread doubles. Send our commands each 11 ms: a gun's heat is whole numbers and depends on the step.
