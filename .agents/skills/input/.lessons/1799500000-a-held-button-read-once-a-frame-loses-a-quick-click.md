---
title: A button read as held once a frame loses a quick click; latch the press
date: 2026-12-02
scope: genres/shooter/controls.cpp
concepts: [button, pressed, tap, quick-click, trackpad, slow-frame, attack, latch, server-frame]
---

A fire button read only as "down now" misses a press that goes down and up between two reads: a
trackpad's click lasts a few milliseconds, so it is lost whenever the frame is slower than the
click (the dearest picture levels) and never at a high frame rate, which reads as "the weapon is
unreliable at high quality". Read `held || pressed` and clear `pressed` at the read
(`button_moves`), for every button a tap must reach (fire, jump, use). The same loss sits one
step on: a command made in a window frame that runs no server frame (or sends no packet) must
keep its buttons for the next one that does (`Listen::taps`, `Remote::taps`).
