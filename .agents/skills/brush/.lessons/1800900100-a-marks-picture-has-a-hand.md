---
title: A mark's picture has a hand; prove the square's frame with a picture that is not the same both ways up
date: 2026-12-04
scope: genres/brush/mark_cut.cpp, games/shooters_edge/q3/client/q3_marks.cpp
concepts: [mark-cut, mark-square, across, down, mirrored, shadow, blob-shadow, pixel-match]
---

`mark_square` builds the two axes a mark's picture runs along (`across`, `down`). For burns and
bullet holes, which a game turns by a random angle, a frame of the wrong hand is invisible: a mirrored hole is just another hole. The shadow under a Quake III figure
showed it. Its blob sits a texel and a half off the middle of its picture, the game turns it by
the legs' yaw and not at random, and with `down` pointing the other way the blob lay five
pixels off the game's own in a close view (98.9% of the frame within 4 levels with the figure
itself exact; 99.998% once `down` was turned).

**The rule:** `across x down = into` (seen from in front with `across` to the right, `down`
runs down), held by `tests/brush_mark_cut_test.cpp`. When a mark, a decal or a sprite is checked
against a game's frame, check it with a picture and an angle that are not symmetric: a fixed
angle and an off-centre picture, never a round blob.

**How it was found:** the game's frame with and without the shadow gives the shadow alone
(one minus the ratio of the two); the same against our frame, printed a row at a time, showed a
shift and not a difference of size or darkness. The picture's centroid printed from the file
(15.5, 14.5 of 32) said why a shift.
