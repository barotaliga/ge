---
title: Whatever rises off a pool asks how high the air stands, not only whether there is any
date: 2026-12-25
scope: engine/render/lava_heat.cpp, engine/render/wgsl/liquid_heat.wgsl, engine/render/lava_air.cpp
concepts: [heat-haze, shimmer, cover, tops, ceiling, floor, set_air_tops, dm2]
---

A `LiquidCover` bit says air touches the melt; a floor 0.2 m over the melt passes that and the haze
drew through it over a whole room. Take the ceiling (`set_air_tops`) instead. To see the haze in a still
picture, draw the view with `r_heathaze 0` as `se-client`'s `--before` and take the difference of the two:
what is left is where the picture bends (a pixel or two, invisible side by side). A ceiling beside
an open cell must not be blended as "very high": give the open cell a ceiling of 0 and its own share.
