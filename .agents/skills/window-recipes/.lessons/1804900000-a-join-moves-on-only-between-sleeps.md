---
title: A map hosted from a recipe loads only between two sleeps
date: 2027-01-02
scope: .agents/skills/window-recipes/, games/shooters_edge/client/window/
concepts: [recipe, sleep, loading, quake3, rtcw, map]
---

- **One `sleep 300` after `map q3dm1` leaves the loading screen up for all 300 s**: each step of the join waits for the
  recipe to let go. Write `sleep 10` and `echo t` by turns, thirty times, and the map is up in about three minutes of a debug window.
- **A sky is checked with marked pictures**: six plain colours, each with its side's letters and an arrow up, and
  `q3dm17` or a beach shows four of them at once.
