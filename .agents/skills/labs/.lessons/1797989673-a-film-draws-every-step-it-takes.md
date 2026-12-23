---
title: A lab's film draws every step it takes and keeps some, never steps twice a draw
date: 2026-12-23
scope: games/shooters_edge/labs/gpu_se_client_game.cpp
concepts: [film, fire-film, one-frame-event, strikes, step-fx, lost-hit]
---

A hit, a burst's births and a thrown case are in one step's `FxFrame` alone. A film that stepped the
effects twice for each picture it drew lost every event of the step between: half the hits left no
mark, and the BFG's one great burn looked like a fault of the game for an hour. Draw each step and
read back every other picture. To tell which it is, print the count at both ends: strikes made in
the effects, strikes the drawer was handed.
