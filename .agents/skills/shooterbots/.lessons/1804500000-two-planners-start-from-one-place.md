---
title: The way's planner and the pilot must start from the same node
date: 2026-12-26
scope: bot/brain/way_through.cpp, bot/brain/pilot_movers.cpp, bot/brain/pilot_rim.cpp
concepts: [quake, campaign, plan, start-node, slab, off-ledge, plan-from, no-route, e2m7]
---

A bot that says "no route" for minutes with a goal it calls open: `way_through` (which picks the
goal and the button) and `plan_from` (which finds the route) each choose the node he starts from. A
start rule put in one alone leaves them at odds: the goal is open from one node and shut from the
other, and no button is asked for. Change both.
The world a pilot traces holds a slab a button raises as raised: standing on it sunk, every trace
from his feet begins in a solid. Print which solid `box_free` fails on before changing a rule.
