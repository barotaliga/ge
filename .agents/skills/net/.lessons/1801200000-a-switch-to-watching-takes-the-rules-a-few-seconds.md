---
title: A Quake II player asked to watch keeps playing for up to five seconds, so a rule that moved him must not judge him again at once
date: 2026-12-23
scope: games/shooters_edge/games/q2/net/q2_net_server.cpp, engine/server/idle.hpp
concepts: [idle, spectator, watch, idle-check, user-info, respawn-delay]
---

`rules->user_info(slot, "spectator", ...)` is a wish: the rules act on it only once the player's
last switch is five seconds old, and `Q2NetClient::spectator` follows after. The idle rule warned
the same player a second time meanwhile. After asking, restart his watch and mark it warned; give
up (drop him) only when his whole time has run again.
