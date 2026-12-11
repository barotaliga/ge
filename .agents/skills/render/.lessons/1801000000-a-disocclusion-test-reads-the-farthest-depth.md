---
title: A temporal resolve's disocclusion test reads the farthest depth of the previous 3x3
date: 2026-12-11
scope: engine/render/taa.wgsl, engine/render/taa.cpp, tests/render_draw_test.cpp
concepts: [taa-u, temporal-fsr, disocclusion, depth-history, silhouette-flicker, upscale]
---

With the jitter, a silhouette's pixel reads the near object one frame and the far wall the next.
A disocclusion test against the previous frame's depth at the same pixel calls that "uncovered"
every other frame and throws the history away, so a still never settles (render_draw_test's
still read 1.5 levels, TAA-U's 0.6). Compare against the farthest depth (reverse-Z: the min) of
the previous 3x3 instead: only a surface farther than everything round it in the last frame is
new. Bisect a temporal pass by turning each term off in the test before guessing.
