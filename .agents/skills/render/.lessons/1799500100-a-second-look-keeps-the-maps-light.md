---
title: A second look of a classic map keeps the map's light and multiplies it as the game did
date: 2026-12-02
scope: games/shooters_edge/classic/app/look.cpp
concepts: [modern-look, painted-light, lightmaps, display-space, fullbright, live-shadows, quality-levels, brightest-colour]
---

The classic games multiplied a texel's ENCODED colour by its light; multiplying the linear
colour by the same number shows half light as about 73% of the painted value: every room
flatter and brighter, which reads as "less natural". And real-time point lights restated from
the map's light entities are not what the map was balanced for (no bounce, other falloff); with
their shadows off they shine through every wall, nearly fullbright. So the modern look lights by
the lightmaps and multiplies in the display's values (`Options::painted_light`), with the
brightness set so a fully lit face shows its painted colour through the exposure (1 /
kWhiteKey), and each game's own level (`painted_gain`: Quake II's style level is 32 against 22;
its software renderer showed coloured light at its brightest colour). Check by the mean
brightness of the same views in both looks (`se-client` draws them side by side): they should
agree within a few percent at every `r_quality` level.
