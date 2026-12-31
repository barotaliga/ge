---
title: A QuakeWorld spectator's own body comes back in the packets; the eye while following is the followed player's
date: 2026-12-30
scope: games/shooters_edge/games/q1/net/qw_follow.hpp, games/shooters_edge/client/window/main_watch.cpp
concepts: [spectator, follow, eye, ptrack, choppy, smoothing, first-person, first-follow]
---

The view that "jumps each second" was the spectator's own echoed body drawn as the eye: the server
moves it only as often as it hears from him. Follow by the player's own entity, smoothed between
packets (`follow_eye`), and re-tell the server who is followed so it sends what that player sees.
Quake II's and Quake III Arena's servers hold the camera themselves: there the client only asks
(`follow_due`). A measure that catches it: count the drawn frames in which the eye stands still
while the followed player runs, on a link with lag and jitter.
