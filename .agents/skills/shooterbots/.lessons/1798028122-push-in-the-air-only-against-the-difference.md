---
title: In the air the feet push only against the difference from the speed wanted, and a leap's speed is had before the edge
date: 2026-12-23
scope: kits/shooterbots/way_feet.cpp
concepts: [way-finding, leap, air-control, drift, run-up, se-way]
---

Quake's air adds speed only up to 30 along the push, so a push toward the goal while he already flies
that way does nothing, and a sideways drift stays for the whole fall: long leaps missed by 60 units.
`WayFeet::push` off the ground pushes along (wanted - have) alone. Two traps showed on real maps only,
never in the box halls: with little time left in the air the wanted speed fell to 0 and he braked just
short of the ledge (keep the leap's own speed until he is over it), and a slow leap from a standstill
never got its speed, since the floor's friction eats a small push (ask for twice the speed until he has
it). Run `se-way --trips=30` on all twelve maps after any change to the feet.
