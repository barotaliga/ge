---
title: A server setting taken during a map is held in three places, and a client that predicts is one of them
date: 2026-12-21
scope: games/shooters_edge/client/remix_live.hpp, games/shooters_edge/q3/net/q3_remote.cpp, games/shooters_edge/q2/net, games/shooters_edge/q1/net
concepts: [remix, cr_physics, prediction, serverinfo, mid-map]
---

Changing the players' physics while a match runs means the rules' own settings, the map tracer's
rules (`tracer->set_rules`) and what each client is told (Quake: the server info over the
movevars; Quake II: the info string; Quake III Arena: the system info). Miss the tracer and the
slide is the old game's on brushes; miss the clients and every step is a correction. Prove it with
the prediction's miss count after the change, not with the server's settings alone. The match's
host keeps the same lines, or the next map goes back to the old ones.
