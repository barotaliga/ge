---
title: Locate what flags in a file by halving the file itself, never a copy beside it
date: 2026-12-03
scope: games/shooters_edge
concepts: [gpl-trace, bisect, probe, idiom, file-scope, glob, data-table]
---

To find which part of OUR file a file-scope trace comes from (the audit is blind, and stays so),
cut the file itself to a range of lines, run `make gpl-trace ARGS=--ours=<file>`, and put it back:

- **A copy of the file beside the original never flags.** Its shapes are then in our tree twice,
  which is what makes a shape an idiom, so every probe passes and says nothing. Halving a copy
  "proved" that no part of a menu table flagged; halving the file itself found the half at once.
- **A probe file in a source directory is compiled.** The game's sources are globbed, so a stray
  `.cpp` breaks the next build of that library. Halve in place, with no build running, and restore
  the file before anything else.
- While the unit is still listed as open the run prints OPEN either way; take its entry out of
  the list first, so a range that flags prints FAIL and one that does not prints nothing.

A wider point from the same row: a header of ten lookups that all take the same trailing default
argument flagged as a whole and by no half. Folding five of them into one record read by member
(`sq_numbered(n).name`) cleared it, and made the callers shorter.
