---
title: A camera that rides a limp body must have that body drawn, from its first death frame
date: 2026-12-16
scope: games/shooters_edge/client/view/death_view.cpp, games/shooters_edge/client/figures/fallen_figures.cpp
concepts: [deathcam, v-deathcam, death-camera, ragdoll, own-figure, head, gib, movetype, torn]
---

Shooter's Edge makes a limp body only from a figure that is DRAWN on the first frames of its death, and the classic first-person view never draws the player's own figure (`FxFrame::has_self`
is false dead). So `v_deathcam` pushes his own figure (`FxFrame::own`, placed dead or alive) into
the frame's models while it is on, or no body ever exists to ride. Gibbed, nothing in the player
move turns his head entity (the server's `avelocity` turns only tossed things), and some progs give
the head movetype 11 (the bouncing missile), which our physics did not run at all: the head hung
in the air until `q1_physics.cpp` ran 11 as the bounce. Stage such a death with the pack's progs
(`se-deathcam --game`) or our own rules, which gib a player below -40 since M94m. A body torn
apart is still one body with its entity (`fallen_of`), and its head's part answers (`dead_head`).
