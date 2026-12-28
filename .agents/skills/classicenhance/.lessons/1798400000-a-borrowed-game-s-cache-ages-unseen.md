---
title: What a game borrows is drawn from the other game's cache, which only its own start remade
date: 2026-12-27
scope: games/shooters_edge/classicenhance/queue.cpp
concepts: [cache, stale, cr-menu, remix, auto-enhance, letters, borrowed]
---

A fault the player sees after a fix landed is often an older cache: Quake wearing Quake II's menu read
Quake II's cache, which nothing remade while Quake was played. Ask first which game's cache the picture
comes from and what version drew it (`stages.txt`), before looking for a new fault in the drawing. Whatever
starts enhancing must name every game drawn (`borrowed_games`), and a rule that leaves a game out
(`auto_enhance` once asked for a palette) says nothing to the player: his textures just stay the pack's.
