---
title: A lent move whose trace rules let a box touch a wall needs its own way out, and only a real map shows it
date: 2026-12-24
scope: games/shooters_edge/rtcw/defs, genres/shooter/collision_sets.hpp, games/shooters_edge/rtcw/net/rtcw_ahead.cpp
concepts: [remix, sv_physics, collision-set, trace-rules, stuck, prediction, correction, objective]
---

Quake's and Quake II's trace rules leave a box touching the wall it met; a move written for
Quake III Arena's rules then reads "starts solid" and never moves again. Every test ground passed;
mp_village stuck the player in seconds. Quake's own move nudges the player out, so a move that
wears its rules must too (`shake_free`).

- Prove a lent move by a player who runs, hops and hugs walls for 30 s on several real maps, and run
  the game's own movement beside it: corrections by all of them alike are the prediction's bug
  (there, a match's objective grounds held solid in the window and open on the server).
- Count corrections beside a moving door apart, or they hide the rest.
