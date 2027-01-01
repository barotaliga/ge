---
title: A test that places a player must first have his sent commands arrive
date: 2027-01-01
scope: games/shooters_edge/games/q3/net/q3_dedicated.cpp
concepts: [serve-player-at, commands-in-flight, packet-batching, placing-a-player]
---

`serve_player_at` while commands are on their way: the client sends several commands in one packet,
so a test that places him right after running one sees nothing wrong, as none has left. Run commands
until a packet goes, place him, then step the server: without the fix he walks off the placed spot.
Before trusting such a test, take the fix out once and see it fail.
