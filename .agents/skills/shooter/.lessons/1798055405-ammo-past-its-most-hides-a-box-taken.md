---
title: A test that starts a player with more ammunition than the arsenal's limit sees a box give its amount and stay
date: 2026-12-23
scope: tests/shooters_edge_lent_remix_test.cpp, games/shooters_edge/q1/server/rules_common_items.cpp
concepts: [ammo-give, arsenal, carry-limit, item-touch, test-setup]
---

`ammo_give` adds, cuts every kind to its limit, and says whether the SUM grew. With 200 rockets under an arsenal
that carries 15, the first box adds its shells, the rockets are cut, the sum falls, and the box counts as not
taken: it gives twice. No player can hold past a limit, so it is the test's fault: empty all four kinds first.
