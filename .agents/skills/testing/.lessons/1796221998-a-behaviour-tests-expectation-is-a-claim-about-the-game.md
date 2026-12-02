---
title: A behaviour test's expectation is a claim about the game: when it fails against a move already held to the game, the claim is wrong
date: 2026-12-02
scope: tests/classic_q3_move_test.cpp
concepts: [behaviour-test, expectation, golden, landing-timer, slick, hop, rounding]
---

Quake III Arena's move was already bit for bit with the game's own when its behaviour tests were
written, and five of them failed. Each failure was a belief about the game that the game does not
hold:

- "A hard landing holds the jump for 250 ms": the landing timer is set and nothing reads it.
- "A dropped player lands": from a unit up, the ground check catches the fall before the slide
  meets the floor and the player hops five times first. Start a test a quarter unit over its
  rest, or step until it rests.
- "A slick floor gives a tenth of the run in a tenth of the time": gravity is added on a slick
  floor and turned along it, so the numbers are not the acceleration's alone.
- "Swimming forward for two seconds": the pool was shorter than that; a speed read at a wall is 0.
- "The same move at any command length": only with the fixed step length set and no button that
  is decided per command.

Print the value in the failure (`CHECK_MSG` with `std::to_string`) and read the move before
touching the move. The fix was the test or the doc sentence every time.
