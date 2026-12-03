---
title: A lossy picture's decoder is part of its format: fix the numbers, then prove the bytes
date: 2026-12-02
scope: genres/brush/jpeg.cpp
concepts: [jpeg, decode-jpeg, inverse-transform, chroma-filter, golden-bytes, parity, similarity]
---

Two correct JPEG decoders give different texels: the inverse transform may be integer or float,
the chroma may be repeated or filtered, and each choice moves a value by a level or two. A ready
library measured against the game's own pictures agreed on 84% of the values (worst 3 levels),
which a pixel match at quality 0 cannot take. So the reader fixes every number in its header
(float multipliers rounded once, the transform's order of operations, the cut toward zero, the
10-bit wrap, the two rounding biases of the triangle filter, the 16-bit colour sums) and is held
to bytes: `tests/golden/brush_jpeg.txt` for small pictures of each form, and
`porting/parity/q3-pictures/run.sh` against the game's decoder on every picture of its packs
(1642 pictures, 0 different). To keep such code ours: keep each float expression's own tree and
move everything else (statements regrouped, tables for what the source spells out, loops for what
it unrolls, constants built from their meaning instead of listed), then run
`tools/similarity.mjs compare` against every file read; a list of the format's marker codes or
of eight scale factors in the source's order fails its `numbers` rule on its own. Change the
arithmetic only with both proofs rerun.
