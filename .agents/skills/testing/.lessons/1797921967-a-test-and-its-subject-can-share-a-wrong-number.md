---
title: Name the game's own constant in a test, never the one the subject uses
date: 2026-12-22
scope: tests/rtcw_match_flags_test.cpp
concepts: [constant, multiplayer, power, false-green, end-to-end]
---

The field that takes a carried objective read the campaign's number for the power, the match hands
out another, and the unit test set the campaign's too: green, while no delivery ever counted. Two
games in one module often number the same thing differently, so a test takes the number from the
table of the game it plays. What found it was a match played end to end by bots: one such run per
feature is worth more than the unit test's tenth case.
