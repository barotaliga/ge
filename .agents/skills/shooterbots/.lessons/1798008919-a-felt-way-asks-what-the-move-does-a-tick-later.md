---
title: A way felt out by sweeps fails where the move does something a tick later; play it to know
date: 2026-12-23
scope: kits/shooterbots/way_look.cpp
concepts: [way-finding, way-play, player-move, step, leap, brink, water-jump, se-way]
---

Every leg the search made was a true set of free sweeps, and still one trip in fifteen failed on real
maps. What the move does that a sweep does not show: a step up counts only when the box has a floor
one tick further on (in a rock crevice it slides back; `WayLook::treads`); a leap must be pressed
before the floor's end, since the jump comes a tick after (`WayFeet`: where he will be next tick); a
turn right before a leap to one side carries him past the take-off (slow down two legs ahead); no
corner is cut on a place beside a brink; the kick out of the water needs the bank's FACE at the
height the move looks, so at a low bank he must first sink. `se-way --trip=N` prints where he was
every few steps beside the legs, which shows the cause in one look.
