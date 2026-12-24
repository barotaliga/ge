---
type: Changed
title: A held weapon's frames take half the room on the graphics card
---

A vertex a frame of a held model is 16 bytes (`render::kHeldVertexBytes`), not 32: the position's floats and the normal folded into one word, as the morph figures keep theirs. A game's whole set of held weapons still has to stay under the device's largest storage buffer (128 MiB on small cards), so twice as many vertices fit. The picture is the same.
