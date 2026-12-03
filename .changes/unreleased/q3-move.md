---
type: Added
title: Quake III Arena's player move, bit for bit
---

`games/shooters_edge/classic` has Quake III Arena's player move (`q3_move`): walking, air and strafe jumping, stairs and slopes, water, flight, jump pads' launches, the weapon's clock and the move's events, as a pure function over a world callback. It is held to a table written by the game's own move, and the `q3-move` lab charts its strafe-jump speed, the effect of the command length and the jump's height. Nothing plays it yet; the game's rules follow.
