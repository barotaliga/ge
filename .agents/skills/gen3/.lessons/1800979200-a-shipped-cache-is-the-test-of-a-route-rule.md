---
title: A route cache shipped with the game is the test of the kit's route rule
date: 2026-12-19
scope: kits/gen3/aas_route.cpp
concepts: [aas, route-cache, rcd, travel-time, clean-room, version-8]
---

A bot map's route cache holds the times the original worked out, so reading it and comparing it
with the kit's own flood (`gen3-formats` with `--content`) finds every rule the kit lacks: the
first ways agreed on 98.6% of entries while the times agreed on 0.4%, which pointed at terms
missing from every time rather than a wrong search. The version 8 times needed the run inside the
goal area (to the start of its first way), the steepness term, rounding up, and the run's length
summed in double; the reader confirmed each against all 64 files. Ask the reader to check its
answers against the shipped data, and expect a few stored low times (cutscene maps) and tables
made with doors shut that no rule reproduces. A long real-data run is minutes in a debug build:
cap it (`--tables`) while iterating.
