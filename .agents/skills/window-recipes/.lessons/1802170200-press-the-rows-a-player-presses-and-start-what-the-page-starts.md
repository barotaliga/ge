---
title: Looking at every page missed a dead one; pressing its START found it
date: 2026-12-27
scope: games/shooters_edge/games/rtcw/menu/, .agents/skills/window-recipes
concepts: [recipe, menu-select, menu-list, dimmed-row, start-server, two-programs, map-list]
---

Every page of a game drew clean, and NEW GAME still could not start a match: its MAP and START rows were
dimmed, because the campaign's packs were mounted and hold no map of a match. A test that hands the page its
maps passes all the same. Read `menu_list` for rows marked `-` on a page whose work should be possible, walk
to it with `menu_select` as a player does (`pushmenu` skips what the rows on the way do), and press the
button that starts something. Rows of another game's (a shirt, an axe) show in the same list.
