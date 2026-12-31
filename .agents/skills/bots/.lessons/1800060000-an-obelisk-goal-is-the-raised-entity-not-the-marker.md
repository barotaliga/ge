---
title: An obelisk's goal is tied to the entity the rules raised, not the map's marker
date: 2026-12-10
scope: games/shooters_edge/games/q3/server/q3_brain_arena.cpp
concepts: [team-arena, overload, obelisk, goal-entity, se-q3-brain, m96f]
---
The bot folder's "Red Obelisk" item is a map entity (`team_redobelisk`), but that is only the
marker clients read the obelisk's state off: the solid, damageable obelisk is another entity the
rules spawn for it, its `activator` the marker. Tying the goal to the marker made every sight
trace stop on the real obelisk, so the bots never took it as their enemy and Overload stayed 0-0.
Tie the goal to the entity whose `activator` is the marker. An obelisk is aimed at straight,
32 units above its foot, without the player aim's reaction and scatter, and not fired at while
its marker's frame says it is down. The lab's `obelisk.red.least` / `obelisk.blue.least` show
whether the attackers hurt it at all.
