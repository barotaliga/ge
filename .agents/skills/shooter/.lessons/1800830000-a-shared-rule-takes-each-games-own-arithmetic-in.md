---
title: A rule lifted out of three games keeps each game's bits by taking the game's own intermediate values in, not by working them out again
date: 2026-12-03
scope: genres/shooter, games/shooters_edge
concepts: [hit-set, hit-rules, blast, bit-exact, golden, lift, middle, remix]
---

The hit set (`genres/shooter/hit_rules.hpp`) replaced three games' blast arithmetic with one
function. Two of the games work out a box's middle differently (`place + (mins + maxs) / 2`
against `(low + high) / 2`), and the two differ in the last bit, which a recorded match would
show as a moved digest. The body handed to the set therefore carries its middle (`HitBody::middle`)
as the game computed it, and the set only measures to it. Where a game's rules run on calls with
their own arithmetic (Quake's rules' `vlen`), the game's own path was left alone and the set took
only the foreign weapons. Before lifting a formula, list every intermediate each caller computes
its own way, and make those inputs.
