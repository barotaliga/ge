---
title: A second worn arsenal is an enum on the row, the body and the server, and the last-rows tests become ranges
date: 2026-12-04
scope: games/shooters_edge/q2/server, games/shooters_edge/q2/net, games/shooters_edge/profiles
concepts: [remix, arsenal, sv-wear, q3-arms, weapon-rows, arsenal-mask, wire, hit-set]
---

Quake II's rules held one other game's weapons by a flag in three places (the row's, the body's,
the server's) and by "the rows from the first of Quake's to the end". A second game's weapons
turn each flag into `SqArsenal` and each open-ended test into a range (`sq_quake_weapon`,
`sq_quake_shot`): grep `kSqQuakeFirst`, `kSqWeaponCount` and `kSqShotKinds` for every table that
is sized or indexed by them (the aim help's names, the worn bar's guns, the missile models, the
effects and render bits, the demo's weapon bit) and add the rows in the same change.

Rows past 32 do not fit the arsenal message's mask. A body that holds none of them is written
exactly as before (the high word follows the ammunition, told by the top bit of the kinds' count),
so no recorded stream moves. The client's known-weapons mask is 64 bits; a `1u << row` over the
table is undefined past 31.

A pairing with nothing to rename is not a looks row: the window reads a looks row as "draw the
classic status bar". The weapons alone are `profiles::kRemixArms`, which `remix_hits` also reads,
and the client sets `sv_wear` from it.
