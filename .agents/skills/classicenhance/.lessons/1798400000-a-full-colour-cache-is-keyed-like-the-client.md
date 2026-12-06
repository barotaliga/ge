---
title: A full-colour game's bake keys its cache by the packs the client keys it by, and its 46 maps light differently
date: 2026-12-06
scope: games/shooters_edge/classicenhance/source.cpp, games/shooters_edge/classicenhance/pipeline.cpp
concepts: [full-colour, content-packs, cache-key, set-key, rebake, surface-lights, inverse-square]
---

The window finds a cache by `classic::content_cache(SearchPath)`, which keys on `content_packs`
(for Quake III Arena, `pak0.pk3` alone). A bake that hashed every `.pk3` in the folder wrote a
cache the window never opened, and it read about 480 MB on every run. `open_full_colour` keys on
`content_packs` too. The pipeline test checks `content_cache(*src.files, root) == report.dir`.

The rebake reads light entities the first game's way (`genres/brush/lights.hpp`: a `light` falls
in a straight line over its value in units). A 46 map's entities fall off as one over the
distance's square, at about 0.46 of their value at 128 units. Most of a 46 map's light comes from
its shaders' surface lights and its sky's sun, which a map's entities never name. Seen from above,
q3dm17's rebake came out mostly black, with white pools under its lights. Check a new family's
light against the map's own lightmaps before calling the rebake done: draw both from above, each
brought to the same median, and compare the percentiles.
