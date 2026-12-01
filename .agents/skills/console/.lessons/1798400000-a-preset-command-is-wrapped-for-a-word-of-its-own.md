---
title: A preset command takes a word of its own by being wrapped, not by growing the engine's
date: 2026-12-01
scope: games/shooters_edge/menu/quality.cpp, engine/console/preset.cpp
concepts: [preset, r_quality, auto, add_preset_command, wrap-command, r_budget]
---

`add_preset_command` answers levels only and refuses any other word ("takes a level from 0 to
N"). A game that wants one more word (Shooter's Edge's `r_quality auto`) finds the command after
registering it, keeps its `fn`, and adds the command again under the same name with a lambda that
handles the word and calls the kept `fn` for everything else, then appends to its values and
related. The help printed for the bare name lists the values row last before `Related:`, so a
test that counts lines from the end moves by one. A setting changed by hand makes `preset_level`
-1: that is the signal an automatic level reads to let go.
