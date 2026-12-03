---
title: Code written from GPL source for a GPL directory is held to the similarity gate too, and passes by its structure
date: 2026-12-02
scope: genres/brush/crossing.hpp, genres/brush/patch_solid.cpp, tools/similarity.mjs
concepts: [similarity, gpl, rewrite, structure, struct-score, parity, tiles]
---

A rewrite that follows the source's order statement by statement fails `tools/similarity.mjs
compare` even with every name ours: the 46 collision's first version failed in nine functions
(struct 0.31 to 0.83) though it was written from behaviour. The owner's rule is that a rewrite must
not trace back to its source, so run the gate on GPL-tier code before the PR, against every source
file read. What moved each function to a pass, with the floats unchanged:

- **One rule where the source writes a test out several times.** A plane against a move was
  inline in four routines; ours is one `crossing` and one `pass_solid`, called with a lambda.
- **Tables for cases.** A cell's four neighbours and six edges became constant tables walked by
  one loop, instead of four near-copies and a switch.
- **Containers for fixed arrays worked in place.** Lists of lines with `erase` and `insert`
  replaced shifting columns in a fixed grid and transposing it.
- **A stack for a recursion**, and one helper for the two halves of a branch that differ by a
  sign (`a + (-b)` is `a - b` to the bit, and `-1.0f * x` is `-x`; `0.0f - x` is not, for zero).

The gate splits a C file with unbalanced braces under `#if` into one huge unit, so runs anywhere
in the file count against a function of ours: 150 matched tokens fail whatever the coverage.
To see which lines match, a scratch copy of the tool that prints each tile's line ranges on both
sides is ten lines of edits (kept out of the tree; wished for as `--tiles`). Re-prove behaviour
after: the goldens, then the parity run.
