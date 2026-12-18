---
type: Fixed
title: QuakeWorld servers send the hit's direction, and sebot turns to it
---

A QuakeWorld server running a mod's progs now sends each player the damage message a classic server sends (the armour and health a hit cost and where it came from), so the view's kick and red flash work there; the QuakeWorld client reads it, and `sebot` turns to a hit from out of sight the way a player does.
