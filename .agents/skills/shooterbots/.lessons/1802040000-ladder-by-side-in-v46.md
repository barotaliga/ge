---
title: A ladder is a side's surface flag in a version 46 map, a contents bit in a version 38 one
date: 2026-12-26
scope: bot/brain/map_nav_ladders.cpp
concepts: [ladder, contents, surface-flag, v46, v38, nav]
---

Bit 0x20000000 of a brush's contents is a ladder in version 38 and "light passes" in version 46, so
windows and grates there read as climbs. Test a contents or surface bit against the map's `family`
before giving it a meaning: the two families number both apart.
