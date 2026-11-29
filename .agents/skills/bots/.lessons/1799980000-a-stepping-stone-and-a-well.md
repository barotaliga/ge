---
title: A platform no floor walks onto is jumped onto, and water over air is left by sinking
date: 2026-11-29
scope: plugins/shooterbots/nav.cpp, plugins/shooterbots/swim.cpp, games/shooters_edge/bots/coop_episode.cpp
concepts: [stepping-stone, moving-platform, dock, island, swim, sink, well, still-since, campaign-lab]
---

- Read a timed-out map by where he stood still and since when (`ended at`, `still from` on the
  lab's done line). Most mission-pack maps that time out end with him still moving (the planner
  exploring); the few still for hundreds of seconds name a real blocker. With `explore to 0 0 0`
  in the trace the graph has no way on from there: look for the mover or the water the nav does
  not join, not for a pilot fault.
- A moving platform's jump links were kept to a floor nothing else reaches (an island), so a raft
  in the lava between two ordinary floors had no link at all (r1m2: the gold key's pit). A stop no
  floor walks onto (`docked` false) is a stepping stone: jumped onto from twice the dock span and
  off down to `kStoneDrop`. The island rule still holds where the platform docks (boss1's ferry).
- Water can hang over air: r2m3's well stops over the room under it. The swim grid had no link
  out of a bottom cell, so the room under it was unreachable. Sink out of the bottom cell (the
  fall run on the move) onto the floor node where it lands.
- A test world for `build_nav` needs a roof: the columns are traced from the world's top less a
  player's height, so a world whose top is its floor has no nodes on it.
