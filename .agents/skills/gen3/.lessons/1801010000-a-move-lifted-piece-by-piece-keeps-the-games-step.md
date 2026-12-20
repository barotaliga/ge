---
title: A player move enters the kit as arithmetic first; the game keeps its step's order
date: 2026-12-20
scope: kits/gen3/body_move.hpp
concepts: [body-move, player-move, friction, lift, golden, float-order]
---

The arena's move is tied to its state record and events, but its pieces (friction, the pull, the
wishes, the view's turn, the water's depth) are pure float arithmetic over vectors. Lift those
first as functions that take the game's numbers in a small record (`Friction`: which brakes apply,
the rates, whether a slow body stops wholly) and leave the step's order in each game; the next
game's differences become numbers, not branches. Keep every expression's operand order exactly
(`accel * seconds * speed` in one pull and `accel * speed * seconds` in the other are both kept),
and run the game's move golden after each swap: a single reordered product moves its bits. Three
hand-written friction loops (ground, ladder, noclip) turned out to be one rule with two switches.
