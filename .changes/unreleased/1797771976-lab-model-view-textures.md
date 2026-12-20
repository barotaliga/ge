---
type: Added
title: The labs' model view draws a material's picture
---

`lab::Shape` carries each vertex's uv (from the meshes' kept texture coordinates), and `draw_shape` colours a triangle whose material has a base colour picture from that picture: perspective-correct, repeating and bilinear, times the material's colour under the same light. A texel with alpha under one half is not drawn, so cut-out surfaces show what is behind them. A shape without uv, or a material without a picture, draws exactly as before.
