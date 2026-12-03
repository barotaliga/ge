---
title: Server-only game code that cannot compile alone is held by copying its arithmetic into the comparison module, case by case
date: 2026-12-02
scope: games/shooters_edge/q3/defs/q3_arms.hpp, games/shooters_edge/q3/defs/q3_body.hpp
concepts: [module-vm, qvm, golden, cases, runner, damage, armour, snap, truncation, float]
---

Quake III Arena's weapons, damage and pickups live in its server's files, which need the whole
game to compile, so they could not be run as a module the way the shared move was. What worked
(the working area's `q3-arms`, 6,131 cases, 0 differ on the first run):

- **Split ours into steps with no entity and no world in them** (`q3_hurt`, `q3_bounce`,
  `q3_pick_up`: a player state and plain numbers in, plain numbers out). The step is then small
  enough that the game's routine can be copied into the module statement for statement with its
  entity fields replaced by an io record, and the module compiler decides every cast and
  rounding, not our reading of the source.
- **One generic case record** (a kind, 32 ints, 32 floats, a player state) and a runner that is a
  parameter: the generator, the golden's line format and the test are written once, and a new
  step is one `case` on each side.
- **Call the shared code as it is** wherever the game has it shared (the item table, the grab
  rule, trajectories, the vector maths); copy only what cannot be reached.
- Check the generator's coverage by counting outcomes in the recording (how many bounces rest,
  how many blasts are out of reach, how many blows meet the battle suit) before trusting a clean
  run: the first generator had no grenade come to rest at all.
- Break ours on purpose once (a constant off by 0.01) and see lines differ.

What the module settled that reading did not: the game has two "snaps" (the move's trap rounds
halves to even; game code's macro cuts toward zero); `ceil(100 × 0.66f)` is 66 in floats, where
the double sum says 67 (a hand-written test expected 67 and was the one that was wrong); a
grenade's aim is normalized twice and the second changes last bits.
