---
title: A fight lost over and over is watched by the enemy's health, not by the count of deaths
date: 2026-12-23
scope: games/shooters_edge/games/rtcw/server/rtcw_tester_guns.cpp
concepts: [giant, venom, spin-up, rockets, trace, lost-fight, save]
---

A bot died 200 times to one giant, and more saves and longer run-ups changed nothing. A line a frame
with the enemy's health (`rtcw-play --trace=2`) showed it in a minute: the giant never lost any. The
big gun was taken out only once he was seen, needed most of a second to turn up to speed and stopped
again while the aim swung round. Out before the meeting, turning on the way up and kept turning, it
won. What he carries into the fight counts as much: health and rockets that lie behind a crate have
no clear line to his eye, so ask the way search for them, not the eye.
