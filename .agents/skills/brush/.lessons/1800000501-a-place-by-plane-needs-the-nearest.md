---
title: A lab that hands a renderer every entity of the map must pick as the game would among those in sight
date: 2026-12-03
scope: genres/brush/app/material_portal.cpp
concepts: [portal, mirror, place-at, portal-place, sight, snapshot, entity-list]
---

A portal surface finds what stands at it by its plane: a place within 64 units of the plane. The
game's renderer only ever sees the entities the player's place can see, so two mirrors in one
plane in two rooms (a ceiling mirror in each team's base) never meet in its list. A lab that
lists every portal entity of the map handed the second mirror the first one's place. The
mirror's own picture was still right (a mirror's eye comes from the plane alone) but its sight
of the map was taken from the other room, so the mirror showed an empty room: 80% within 4
levels where the other base held 99.99%.

**The rule:** where a rule of the original leans on a list the server filtered, the code that
takes an unfiltered list must not take the first match. `place_at` takes the place nearest the
surface's middle among those in the plane; with one candidate it is the same answer.

**How it was found:** the modern look draws a portal's view with no sight culling, and showed
the right room in a mirror the classic picture left blank; the original agreed with it.
