---
title: Draw a game's textures by the area they cover before writing words for what they are
date: 2026-12-23
scope: games/shooters_edge/classic/content/struck.cpp
concepts: [struck-surface, texture-name, surface-class, coverage, contact-sheet]
---

Names lie: Quake's "woodflr" is flagstone, Quake II's "floor3" is a steel tread, its "ceil" a lamp.
Sum each name's face area over every map of the packs, sort, and look at a contact sheet of the
first fifty before writing the words: the engine's plain words had left 58% of Quake II's walls and
half of Quake's as unknown, drawn as grey stone. The sheet stays private, as every picture of a pack.
