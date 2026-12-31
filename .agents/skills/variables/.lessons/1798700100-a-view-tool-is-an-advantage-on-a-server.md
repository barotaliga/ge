---
title: A tool that moves the view needs a hold on joined servers, not only a cheat flag's word
date: 2026-12-27
scope: games/shooters_edge/client/view/view_from.cpp, games/shooters_edge/classic/rulesets.cpp
concepts: [fair-play, ruleset, cheat, debug-view, joined-server]
---

`r_viewfrom` was made to take a picture of a fault, with no cheat flag, and drew the world from any
place while playing on a server. A setting that is only for looking (a view, a trace, a marker) asks
`remote_playing` before it draws, and goes on `kOurs` too. The lock list alone is not enough: a
player on `default` is held by nothing.
