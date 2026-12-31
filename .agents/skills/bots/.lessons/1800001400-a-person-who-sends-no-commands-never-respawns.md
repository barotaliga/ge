---
title: A lab's person who sends no commands never respawns, and the bots' scores stall
date: 2026-12-05
scope: games/shooters_edge/games/q3/labs/gpu_se_q3_single_lab.cpp
concepts: [lab-person, respawn, client-think, single-player, arena-bots, rules-ask-settings]
---

- Quake III Arena's rules run a person's frame only when his commands come: a seat that sends
  none dies once and lies there, the bots spend the match on a body that never stands, and the
  scores stop climbing (q3dm3: 7 frags in 65 s, then none for four minutes). Send the person a
  command every pilot step, the trigger pressed now and then so a death ends.
- Settings the rules change at a level's start (an arena's `fraglimit`) are asked of the server's
  console as lines (`Q3Game::console`), not written into `Q3Settings`: the window's server and the
  dedicated one both run them, the console shows the new value, and a borrowed server (whose
  settings are the owner's, read-only) needs nothing of its own.
