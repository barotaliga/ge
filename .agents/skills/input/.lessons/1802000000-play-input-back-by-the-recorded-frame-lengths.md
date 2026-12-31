---
title: Play input back by the recorded frame lengths, never by the events' times alone
date: 2026-12-31
scope: engine/input/controls_tape.cpp
concepts: [controls-recording, play-back, frame-times, freeze, drift, clock]
---

A step's result depends on the frame's length, so the same events at the same wall times on another
machine take the player elsewhere: the `input-controls` lab's player ends 180 units off after one
half-second picture, and 0 off when each recorded frame is stepped with its own length. So the game
must measure its frame by the clock the deck returns, and a held key's time by it too. One second
`now_ns()` anywhere in the frame brings the drift back.
