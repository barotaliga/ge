---
title: A test that hands a player ammunition over the carry limit sees boxes taken twice
date: 2026-12-23
scope: games/shooters_edge/q1/server/rules_common_items.cpp, tests
concepts: [ammo-give, ammo-amount, carry-limit, stage, item-touch]
---
`ammo_give` says a box was taken when the sum of the four kinds grew. A stage that first sets 200 rockets
(the limit is 100) has the first box clamp those down, so the sum falls: the shells are given, the box
stays, and the next frame gives them again. Before testing amounts, set every kind within its limit.
