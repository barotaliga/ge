---
title: A picture compared with the original draws on the game's clock, or flickering lights score low
date: 2026-11-30
scope: games/shooters_edge/labs/
concepts: [se-original, light-styles, flicker, picture-score, within4, software-look]
---

The `se-original` lab's frame drew its light styles at the view's time, not the server's, so a
map full of flickering torches (e3m1, e4m1) scored 10 to 30 points lower than a steady one with the
same renderer. The original draws styles at its own clock (`sv.time` at the shot), so the lab sets
`view.time_s` from the game's clock before `draw_world`. When one map scores far below its kind,
check that every animated thing (styles, sky scroll, warps) runs on the same clock first.
