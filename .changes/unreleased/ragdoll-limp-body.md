---
type: Added
title: Limp bodies for deaths in any game (engine/ragdoll)
---

The engine can now make a dead creature's body fall as a body instead of playing a death animation. A shape (biped, quadruped, chain or lump) is fitted to the creature's mesh as it stood at death, takes the killing blow at the point it landed, and goes limp as its muscles let go over a fraction of a second. It falls through the game's own world, comes to rest, and carries the creature's mesh with it. The `ragdoll` lab shows a body's deaths under each kind of blow.
