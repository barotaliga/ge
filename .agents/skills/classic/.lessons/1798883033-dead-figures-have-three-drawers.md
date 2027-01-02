---
title: A filter on dead figures must reach three drawers, and a limp body has no death frame to ask
date: 2027-01-02
scope: games/shooters_edge/client/figures, games/shooters_edge/client/world, games/shooters_edge/games/q3/client
concepts: [dead-bodies, gibs, filters, ragdoll, picture]
---

`cl_deadbodyfilter` worked on a dead player's last frame and on nothing else for months, and no test said so:
with `v_ragdoll` on the same body is a limp one, which has no death frame, and it stayed on the floor. A
setting about the dead goes through all three places that draw them: `filtered_models`
(`world_models_place.cpp`: animated figures by `resting`, placed limp ones by `fallen`), `FallenMeshes::draw`
(limp bodies of a game that draws meshes) and that game's own figures (`q3_things_meshes.cpp` `add_figure`), and
its thrown pieces besides (`q3_effect_meshes_kept.cpp`). Ask `fallen_hidden` for a limp one. The labs `se-deaths`,
`se-q2-deaths` and `se-q3-deaths` take `--cvars` and film the animated death beside the limp one, so one run
with the setting on shows both.
