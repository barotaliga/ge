---
title: A game that tells every death is taken at its word; a death guessed from a player's state is the fallback
date: 2026-12-04
scope: games/shooters_edge/client/demos/demo_scan.cpp
concepts: [hotspots, demo, kills, death-notice, quake3, scan]
---

The scan told a death from a player's state and matched it to a frag gained. On a real Quake III
Arena client recording that gave 1 kill and 30 deaths of no known cause in a minute: other
players' health and scores are not in such a recording. The game sends a notice of each death
(victim, attacker, means), so the reader keeps them (`DemoNotice`) and the scan uses those alone
for that family (`DemoKill::told`). Before writing a detector over states, look for the event the
game already sends; and read a real recording of each family, not the scripted one, before
calling a family read. A death whose killer the recording cannot show is `unknown` or `player`,
never `world`: only a recording of every player knows no player did it.
