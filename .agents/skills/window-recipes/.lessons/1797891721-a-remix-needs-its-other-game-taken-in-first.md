---
title: Classic remix in a recipe needs the other game taken in by a run of its own, and a figure needs a player in view
date: 2026-12-21
scope: games/shooters_edge/client/remix/remix.cpp, .agents/skills/window-recipes
concepts: [recipe, remix, cr-enabled, take-in, cam-chase, hostline]
---

`fs_basedir_q1` set beside `--game=q2` is not enough: the console says a second game must be loaded
until a run with `--game=q1` has copied it in (same `XDG_DATA_HOME`). Export `HOME`,
`XDG_DATA_HOME`, `SDL_AUDIO_DRIVER=dummy` and `ASAN_OPTIONS=detect_leaks=0` in every shell call,
since a call without them writes to the real settings and dies on the leak report. The settings are
kept between runs, so pass `cr_items=` and its like empty or the last recipe's values stand.

A change during a map reads the world again behind the picture: about 45 s in the debug window, so
`sleep 60` before the screenshot. To see `cr_player`: `cam_chase 1` in Quake (with `sv_cheats=1`), a
bot in Quake III Arena (`hostline addbot sarge 3`; `hostline` is that game's server console).
