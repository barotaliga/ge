---
title: A figure that "never animates" is found at the draw call first, the source second
date: 2026-12-16
scope: games/shooters_edge/client/world_models.cpp, games/shooters_edge/client/fallen_figures.cpp, games/shooters_edge/q1/server/rules_common_player.cpp
concepts: [player-frames, death-frames, attack-frames, ragdoll, v-ragdoll, entlist, bot-demos]
---

A report that other players never fired or died looked like a dropped frame field. It wasn't:
every path (listen server, hub recordings, MVD, QWD, joined games' parser) carried the shot and
death frames to `prepare_models`. A one-line stderr print after `frames_of` (entity, distance,
server frame, the GPU's pair) under `-demovideo`, and `entlist` in a `-recipes` window, settle
it in minutes. The real causes were elsewhere: bot demos recorded before the arena rules played
Quake's frames, the arena's own rules playing only run and stand, and `v_ragdoll` taking the body
on the first death frame. Probe the drawn frame before reading parsers, and check the recording's
date against the rules' history before trusting an old demo as a repro.
