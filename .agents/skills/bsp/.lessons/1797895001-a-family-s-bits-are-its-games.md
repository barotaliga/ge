---
title: A map played by another family's rules needs its brush bits rewritten, and a start for one player
date: 2026-12-21
scope: kits/bsp
concepts: [remix, foreign-map, contents-bits, surface-flags, ladder, window, player-start]
---

Versions 38 and 46 spell brush contents and surface flags with the same integers meaning other
things. Read raw under the other game's rules, Quake III Arena's bot hints became ladders and
currents, and Quake II's glass let shots and players through. `bsp/rule_bits.hpp` rewrites them
by meaning; call it wherever a map of one family reaches a trace of the other.

A Quake III map often has no `info_player_start`, only deathmatch starts: a game that begins alone
then puts the player at the world's origin, in a wall. `client/remix/remix_arena_map.cpp` copies the
first deathmatch start. Look at a real map in the window, not only at a fixture: the fixture had a
start, and its brushes had no such bits.
