---
title: A new HUD element lands off by default (show false) so no look's stock picture or lab digest moves, and a strip needs no engine change
date: 2026-12-04
scope: games/shooters_edge/hud/layout.cpp, genres/shooter/frag_feed.hpp, genres/shooter/team_overlay.hpp
concepts: [hud, strip, opt-in, digest, frag-feed, team-overlay]
---

The frag feed and the team overlay (M79) are plain `Kind::strip` elements whose cells carry their
own text, width, colour and alpha, a line a row (`breaks`). Nothing in `engine/hud` had to change:
the layout already gives every element `hud_<id>_show/anchor/x/y/scale/alpha`, so "cvars for
positioning" cost nothing. They are registered with `show = false` in every look; with that, the
classic look at quality 0 and every lab's digest stay as they were, and the feature is a player's
choice. A table whose columns must line up measures every row first and gives each column's cells
the widest entry's width (`team_cells`); a column no row fills is left out so the gaps do not show.
