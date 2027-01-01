---
title: A trial by an agent with only the skill finds what tests do not; give it a live way to see the result
date: 2027-01-01
scope: games/shooters_edge/cli, games/shooters_edge/client/window/crash_note.cpp, engine/cli/game
concepts: [trial, skill, log, buffering, next-step, dry-run]
---

Every command passed its tests, and the trial still lost minutes: the game's stdout went to its log file through
a full buffer, so the log `next` pointed at was silent until the game closed. A command whose `next` says "read
the log" is tried with the program still running. The same trial showed an empty first answer on a fresh
install (nothing set means nothing asked: do the obvious next search instead of naming it), and a row given
back by a second command carrying the wrong number.

Set it up with a HOME of its own, wrappers for the two programs on PATH, `install-skills` into an empty folder,
and an Xvfb display; forbid the agent the source tree and the web.
