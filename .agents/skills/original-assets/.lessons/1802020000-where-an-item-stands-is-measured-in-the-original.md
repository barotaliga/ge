---
title: How high a game places an item is measured in the original, item by item
date: 2026-12-24
scope: games/shooters_edge/classic/own_items.cpp
concepts: [item, floor, offset, mins, agent-ents, mission-pack, sunk]
---

Quake's powers lie 24 over the floor, so a mission pack's two new ones were placed the same way and
stood sunk to their necks: their boxes start at the floor. Nobody's test sees it. The original says
it in seconds (`classic-compare` skill): `tools/agentshot.py --game hipnotic --map hip1m2 --fixed
--ents 3 --ents-filter item_artifact --out /tmp/x` in the original's checkout, then read `mins` z of
each class: -24 is the powers' offset, 0 is the floor's.
