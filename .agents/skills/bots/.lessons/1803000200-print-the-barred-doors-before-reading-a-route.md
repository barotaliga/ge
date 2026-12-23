---
title: A bot that knows the exit but keeps exploring has a door wrong: print the barred doors
date: 2026-12-22
scope: bot/brain/way_through.cpp, bot/brain/way_init.cpp
concepts: [campaign, exit, barred, crossings, updraft, hopeful]
---
When the plan's log shows `exit ... (0 shut)` for half a second every 20 s and `explore` between,
the exit is reached only in the hopeful spell (every door taken as open): one door in
`WayThrough::barred` shuts the way. Print the barred edicts with their boxes and look for a link
whose straight line passes one it does not really pass: e3m5's draft (`NavLink::updraft`) goes up
and over a trap door the line runs through. The opposite, a bot walking about on one spot with
"a mover in the way", is a door that is shut and not counted: e4m2's lid over a teleporter.
