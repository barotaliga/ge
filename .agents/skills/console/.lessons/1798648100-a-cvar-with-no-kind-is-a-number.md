---
title: A cvar added with no `.kind` may hold a number, and a text default reads as "0"
date: 2026-12-30
scope: games/shooters_edge/net/download_cvars.cpp
concepts: [cvar-kind, text, fallback, default-value]
---

`cl_map_sources` was added with a list of addresses as its `.fallback` and no `.kind`: its value was
"0", so the feature did nothing and nothing said so. The tests set the config field and never read the
setting. Give a text setting `.kind = CvarKind::text`, and test what the registered default reads as.
