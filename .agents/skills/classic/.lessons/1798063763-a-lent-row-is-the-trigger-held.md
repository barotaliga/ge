---
title: A gun lent to another game's rules is its trigger held down, so the row takes the steady pace and spread, not the first shot's
date: 2026-12-23
scope: games/shooters_edge/classic/lent_things.hpp, games/shooters_edge/rtcw/server/rtcw_lent.cpp
concepts: [remix, lent-things, weapon-table, spread]
---

`LentArm` has one refire and one spread, while a gun whose aim opens as it fires and settles between shots has
several of each. Fill the row with what a held trigger comes to (the pace between shots, the spread it settles at) and
check both against the game's own gun-range lab, whose figure is a standard deviation: a square spread of half-width
`s` reads `s / sqrt(3)`. A beam that both hits at one rate and burns rounds at another keeps both by moving the damage
and the refire together (harm a second and rounds a second are what a player feels). Every number the row needs that is a literal in the
module's rules becomes a named constant used in both places; a second copy in the row would drift.
