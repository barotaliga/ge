---
title: A carried weapon of ours is one still model and a pose a frame, not a frame a pose
date: 2026-12-23
scope: games/shooters_edge/classic/vweps.hpp, games/shooters_edge/client/world/world_models_items.cpp, games/shooters_edge/client/world/world_models_read.cpp
concepts: [carried-weapon, vweps, held-pose, morph, memory, quake-2, figure]
---

Quake II keeps each carried gun in a file of its own with a frame for each of the figure's 198, in
every figure's folder. A weapon of ours posed the same way would hold 198 copies of 2000 triangles
for each of ten weapons and each folder. `poses_of_gun` fits where the gun is in each frame instead
(measured in `attack1`, where it points ahead), and the draw, its shadow and its light all move the
one still model by it (`hold_in_place`, `BodyPose::in_hand`). Do the same for the next game that
keeps its carried guns apart from its figure.
