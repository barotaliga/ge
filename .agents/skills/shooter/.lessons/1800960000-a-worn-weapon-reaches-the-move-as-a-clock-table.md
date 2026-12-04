---
title: Another game's weapons reach Quake III Arena's move as a clock table, and its missiles carry their hit set
date: 2026-12-04
scope: games/shooters_edge/q3/server, games/shooters_edge/q3/defs
concepts: [remix, sv-wear, worn-arms, worn-clock, q3-move, hit-set, missile, test-harness]
---

Quake III Arena's weapon clock runs inside the player's move (shared with a client's
prediction), so a worn weapon cannot keep its clock in the rules as the other two servers do. The
move takes a small table (`Q3WornClock`: the time a shot adds and the rounds it takes by weapon
number, and whether the first weapon fires without a touch); the rules keep the rows and fire
them when the move's fire event comes back. The rounds a shot really took (a two-round weapon on
its last round) are the difference of the slot's rounds across the move.

A missile outlives the shot that launched it, so the set goes on the entity (`Q3Ent::hits`): its
sweep, its own hit's push and its blast all read it. A missile with no damage of its own (a
grenade that only bursts) must not spare the one it touched from its blast.

Staging a player on the Quake III Arena server in a test: the view is the command's angles plus
the state's `delta_angles` (the spawn's facing), so zero them each frame to aim by the command;
and health above the state's maximum drains a point a second, so raise the maximum with the
health or a measured damage reads one too many.
