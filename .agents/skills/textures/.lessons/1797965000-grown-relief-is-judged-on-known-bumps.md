---
title: Relief read off a painted texture is judged on textures whose bumps are known, by the angle of its slopes
date: 2026-12-22
scope: engine/blueprint, engine/lab/labs/blueprint_truth_lab.cpp
concepts: [relief, normal-map, upscale, likeness, truth, dither, rivets, metric]
---

Tuned by eye, a grown texture's relief drifts to whatever looks busiest: a height made from lightness
looks sharp lit and is wrong nearly everywhere. Bake a library recipe, paint it small as an old
texture was (a lamp, a shrink, a palette's dither), grow it back and take the cosine between the two
fields of slopes: strength drops out and only the shape counts. Per-pixel error rewards a flat map,
so it is no use here. Two finds came from that number: the palette's dither must go before
anything reads slopes, and small domes must be lifted out first, since their cap and rim read as
two steps. Real pictures then show what the library cannot (lettering, pipes, painted rust).
