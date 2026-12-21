---
title: Quake III Arena's rules run under two servers, and a setting held by one is not read by the other
date: 2026-12-21
scope: games/shooters_edge/q3/server/q3_server*.cpp, games/shooters_edge/q3/net/q3_dedicated*.cpp
concepts: [server-setting, lab-server, live-server, prediction, sv_physics, cr_physics]
---

`Q3Server` (the rules' runner: the labs, `shooters_edge_q3_server_test`) and `Q3Serve` under
`q3_dedicated*` (the match a player starts, `sesv`) both hold the rules, each with its own cvars.
`sv_physics` was registered and read only by the first, so its tests and lab passed while
`cr_physics` did nothing in any match played.

- Register a rule's setting in `bind_rules` and read it in a function both call at a map's start
  (`q3_read_item_settings`, `q3_read_physics`).
- A setting the move reads also goes in the system info and in `Q3Predict`.
- The test that proves it is `shooters_edge_q3_remote_test`: a match served, joined and predicted.
