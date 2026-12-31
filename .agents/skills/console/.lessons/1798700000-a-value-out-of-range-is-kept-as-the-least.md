---
title: A config's 0 for "off" is kept as the setting's least when its range starts above 0
date: 2026-12-26
scope: games/shooters_edge/games/q1/client/nquake.cpp, games/shooters_edge/client/view/present.cpp
concepts: [clamp, leftovers, settings-pack, bob-cycle, older-save]
---

A settings pack's `cl_bobcycle 0` was stored as 0.05, so it meant a very fast bob, and the check that
drops a pack's leftovers compared 0 with 0.05 and left it in. When a pack or another client's config
says 0, compare what the setting keeps, and check that its least still means what 0 meant.
