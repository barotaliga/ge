---
type: Added
title: A held weapon can turn to clear glass
---

`render::HeldDraw::cloak` (0 to 1) draws a held weapon and its hands as clear, rippling glass over the finished world, with enough of the weapon left to tell which one it is: for a player who has turned invisible. `cloak_falter` lets it flicker as the power runs out, and `viewmodel::step_cloak` times both. A weapon with no cloak is drawn as before, at no cost.
