---
title: A map's lifts, bridges and gates are all func_door; tell them apart by what they do
date: 2026-12-24
scope: bot/brain/map_nav.cpp, bot/brain/nav_elevator.cpp, bot/brain/way_through.cpp
concepts: [func-door, lift, toggle-door, bridge, crusher, stuck, press-and-leave]
---

A bot that presses a button and walks away has usually opened a way the nav holds as something else.
Before touching the planner, look at the mover the button names: its box, where it rests, its top
against the floors round it at each stop. bunk1 had two in one map: a bridge hung on posts taken for
a lift, and a lift in a niche 56 wide taken for a gate because a floor had to be 64 each way.
Scan every map's movers with the new test before widening one (two others matched here).
A bot that waits beside a mover may be what holds it: a swimmer under a plat, a foot on its plate.
