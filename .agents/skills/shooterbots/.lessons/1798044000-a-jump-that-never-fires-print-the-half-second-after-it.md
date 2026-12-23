---
title: A blast jump that gives no lift: count the rockets first, then print the half second after the ask
date: 2026-12-23
scope: bot/brain/launcher_fire.cpp
concepts: [rocket-jump, handarc, pitch, raise, launcher-ready, quake-ii]
---

hangar2's flips were pressed ten times and none rose over a plain jump. The rocket count (7 before,
7 after) said no rocket left the launcher; a line a command for 0.45 s after `shot_now` (weapon held,
buttons, view, velocity) showed the press landing while the launcher was still coming up. Before
that, no flip was pressed at all: the wanted pitch was 65 and the view stood at 33 for minutes. When
a view stops short, print the mouse hand's own `x`, `y` beside the bot's view: anything added on top
of the hand (`arc_pitch`) must stay small, since the hand clamps at 88 degrees by itself.
