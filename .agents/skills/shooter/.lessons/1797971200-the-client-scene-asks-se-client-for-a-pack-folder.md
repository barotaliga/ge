---
title: se-client's --game is the folder that holds the packs, and the living light's first picture of a map takes minutes in debug
date: 2026-12-22
scope: games/shooters_edge/labs/gpu_se_client_lab.cpp, games/shooters_edge/client/world_living.cpp
concepts: [se-client, living-light, pictures, cache, debug-build]
---

- Quake II's packs lie one level down: `--game=<install>/baseq2`. The parent fails with "no map".
- `se-q3-world` takes the parent (`--basedir=<install>`), and draws one look a run: run it twice for
  a before and after.
- Monsters stand in the picture with `--progs=campaign` and a view beside a placed one.
- The field is kept by its content (`default_cache_root()/living`), so the second run of a map
  loads it in seconds. A change to the solver, the lamps or a colour makes a new key.
