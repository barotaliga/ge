---
title: A blended pass that writes no depth goes after everything that can stand behind it
date: 2026-12-10
scope: kits/bsp/app/bsp_draw.hpp, games/shooters_edge/client/world/world_draw.cpp, games/shooters_edge/client/world/world_extras.cpp
concepts: [see-through, bsp-liquids, pass-order, depth-write, teleporter, flames, models, telealpha]
---

The world's see-through faces ("bsp.liquids") test the depth and write none, so any pass after
them that tests the depth (models, flames) draws over a see-through face whatever lies behind
it: a torch and its flame behind a teleporter showed in its face. The fix is the order, not a
depth write: `encode_bsp(..., false)` then `encode_bsp_over` after the models and the flames,
where the engine's own water is drawn. When something shows through a face, find the pass that
writes no depth first, and print the options' `liquid_alpha` rather than trust a cvar's name
(`r_telealpha` empty follows the water's, 0.666 in the run that showed the bug). A dark room behind makes a see-through face look
solid in a picture: hold it with a with-and-without pair at an opacity near 1 (`se-see-through`).
