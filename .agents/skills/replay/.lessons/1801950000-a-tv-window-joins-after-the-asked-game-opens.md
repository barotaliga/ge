---
title: A TV window started on another game joins only once that game is open
date: 2026-12-17
scope: games/shooters_edge/client/main_frame.cpp, games/shooters_edge/client/tv_live.cpp
concepts: [tv, se-tv, fs-basegame, game-switch, live-eye, demo-track]
---

`se -tv <node> +set fs_basegame q3` starts on Shooter's Edge's own game and opens Quake III a
few frames later (the install is taken in, then opened). A broadcast joined on the first frame
opened its first blocks against the wrong packs ("no map maps/q3dm17.bsp") and stopped. The
window now holds the broadcast while a game is asked for or being taken in (`folder_ask`,
`copy_in.running()`). Checking a live eye switch in a debug window: frames run near a second
each, so `demo_track` shows only after the blocks already converted have played; wait a minute
before the picture, and remember `following()` changes at the next block, not at the call.
