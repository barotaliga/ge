---
title: A traced routine is given a new split, not new names; float results stay by identities that are exact
date: 2026-12-03
scope: games/shooters_edge/classic
concepts: [gpl-trace, rewrite, bit-exact, golden, struct, split, table, float-identities]
---

Rewriting flagged units of a player move clear of `make gpl-trace` with every golden bit
kept. Renaming locals or reordering independent statements does not move the `struct` score: the
gate renames for itself. What clears a unit is a split of our own:

- **A value for what was three locals** (a wish: direction and speed), so every caller reads
  differently and the routine that takes it is two lines.
- **A table for a ladder of ifs** (the eight ways a wish runs against the view as a 3 by 3 grid
  of signs; gaits; a landing's sounds by hardness; a weapon order as rows of item, ammo, rounds).
- **A small type that owns a formula** (a fall inside one step that solves its own speed at the
  ground) and a state type whose methods are the loop's body (a slide as legs over the planes it
  holds), each method a unit of its own.
- **A step as named phases** (hear the command, open the step, face, one way of moving) with a
  `switch` on the mode where early returns were.

The floats stay bit for bit by identities that are exact in IEEE 754, and only those: `a + -b`
is `a - b`; `-1 * x` is `-x`; `x + y` is `y + x`; a product by a power of two (`4 * (g / 2)` is
`2 * g`) is exact; `a * b` is `b * a`. Reassociating (`(a * b) * c` as `a * (b * c)`), factoring
a common term out of a sum, or turning a division into a product is NOT. Keep each comparison's
sense for a NaN (`!(x >= k)` is not `x < k`). A scenario that draws from the RNG keeps the order
of its draws exactly.

After each file: the file's own tests (they hold the goldens), then `node tools/similarity.mjs
audit --side=gpl --ours=<file>`. A unit that still flags gets another split, never a look at what
it matched. A new helper is a new unit and is audited too (one came back flagged once).
