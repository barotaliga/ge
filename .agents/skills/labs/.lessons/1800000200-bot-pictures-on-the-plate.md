---
title: Every bot route picture is drawn on the live map's plate
date: 2026-11-29
scope: games/shooters_edge/games/q2/labs/gpu_se_q2_unit_lab.cpp, games/shooters_edge/livemap/route.hpp
concepts: [route-picture, plate, draw-route, se-q2-unit, gpu-lab]
---

- The owner wants every bot picture on the live map's plate (`lv::build_plate` + `lv::draw_route`):
  shaded floors and the map's own textures, not outlined floor triangles. The plate lives in
  `shooters_edge_livemap`, which builds with the GPU, so a lab that draws on it is a `gpu_*_lab.cpp`
  (renamed, same lab id). Quake II needs `cl::game_palette(files, store, content)` and the search
  path for its textures; keep an outline sketch only for fixture maps with no palette.
