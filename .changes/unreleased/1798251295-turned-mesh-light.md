---
type: Added
title: A small picture of a mesh takes the caller's own light and reads its texture without grain
---

`ge::overview::draw_turned`'s `TurnView` has a `light` (an ambient share, a direct share and a direction in
the picture's or the mesh's own axes) in place of the picture's key light and rim, and `filtered`, which
averages the texture down for its size in the picture. Both are off by default, and the picture is then
the same to the bit.
