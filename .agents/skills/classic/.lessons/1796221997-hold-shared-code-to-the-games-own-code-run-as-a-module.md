---
title: Hold a classic game's shared code to the game's OWN code, compiled as a module and run on our module VM
date: 2026-12-02
scope: games/shooters_edge/q3/defs/q3_move.cpp
concepts: [module-vm, qvm, golden, recording, bit-exact, player-move, trap, harness]
---

Quake III Arena's move, item table and math compile, unchanged, into a module with the game's own
module compiler; `genres/progs/qvm.hpp` runs it. A small `vmMain` hands the host the address of a
player state and an io record, and the host answers the module's traps (trace, point contents,
snap, sine, cosine, square root) from OUR world and libm. Every scenario is then stepped twice, by
the module and by our C++, and compared line by line (the working area's `q3-move`). The golden
table is the module's, so it says "the game does this", not "we did this last week".

What made the first run agree to the bit, and what to copy for the next piece (weapons, items,
trajectories):

- The record a module keeps IS our struct (`q3_state.hpp` is laid out at the module's offsets), so
  the host copies it in and out whole. The harness reports `sizeof` both ways and the host refuses
  a mismatch.
- A module has only 32-bit floats: a `double` in the game's source is a float there, a constant
  folded in double is then rounded to float. Write ours in float in the written order; a
  transcendental is the host's (our libm in double, rounded to float).
- Fold EVERY command's whole state into a running hash and print a line every Nth command; a
  difference anywhere then shows in the next line, and `--every=1` finds the command.
- Give the scenarios' stepper as a parameter (`Q3MoveStepper`): the same scripts drive the module,
  our move, and a lab's watcher.
- Chart the scenarios as well as hashing them. Two sides agreed bit for bit on a course whose
  ramps neither touched: the fixture writer calls a slanted brush's leaf solid by the leaf's
  centre, and a ramp cut corner to corner leaves the centre on the slope. The lab's side view
  showed it; the hash never would.
