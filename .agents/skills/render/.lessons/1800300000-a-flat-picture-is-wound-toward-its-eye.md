---
title: A flat picture built toward the eye is wound toward it too, or a one-sided material hides it
date: 2026-12-04
scope: games/shooters_edge/games/q3/client/q3_effect_meshes.cpp, games/shooters_edge/client/world/world_materials.cpp
concepts: [winding, culling, one-sided, sprite, picture, add-q3-picture, front-face, material-draw, modern-look, material-over, begin-materials-over]
---

Two things from drawing a game's effects by its materials in both looks:

- **A picture that faces the eye must be wound to face it.** The material pipelines call a
  triangle a front when its corners run counter-clockwise as the eye sees them, and a material
  that draws one side alone (the default: digits, a drip of blood) drops the rest without a
  word. Bursts and smoke draw both sides, so a flat picture wound the wrong way looked right for
  every effect that was tried first and vanished only for the score's digits: the mesh was laid
  out, its material read, nothing was dropped for room, and nothing showed. Before looking for a
  missing material or a full buffer, check the sign of `cross(b - a, c - a)` against the eye
  (`tests/shooters_edge_q3_effect_meshes_test.cpp`,
  `a_picture_is_wound_to_face_its_eye_and_reads_left_to_right`). The map's own flat pictures use
  the corner order `{0, 3, 1, 3, 2, 1}`; a new builder that follows it needs no thought.
- **Things drawn by materials reach the modern look through the scene that is played over it.**
  The modern frame already plays a map's materials over itself (flames, fog, the map's sky), so
  a game's things need no second drawer there: make them with that scene
  (`read_materials_scene`), hand the frame's meshes to `prepare_over`, and ask for the frame's
  things BEFORE the modern frame's lights are set (`begin_materials_over`), because the lights
  the things carry are part of that frame's moving lights. Asking after means a rocket that
  lights nothing until the next frame.
