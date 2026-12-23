---
title: A pale thin layer blended in light over the dark is far brighter than the display's blend
date: 2026-12-23
scope: kits/brush/app/material_draw.cpp
concepts: [mist, alpha-blend, display-space, under_blend, too-bright]
---

A strip of haze at 12 % over a night sky read 34 of 255 where the classic picture has 19. The haze's
colour and alpha were right and so was the fog: the blend itself was in light. Before looking for a
wrong fog or a wrong white, add the two display values by hand: if the classic picture is their
display blend and ours is their blend in light, the stage wants `OverColour::under_blend`, which reads
the frame under it.
