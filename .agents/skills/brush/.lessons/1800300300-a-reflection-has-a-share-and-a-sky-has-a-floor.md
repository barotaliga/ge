---
title: A blend factor that reads the frame's alpha is a mask, and an additive sky needs a floor
date: 2026-12-22
scope: kits/brush/material_face.cpp, kits/brush/app/sky_behind.cpp
concepts: [dst-alpha, reflection-share, tcgen-environment, additive-sky, flat-fog, black-sky, side-by-side]
---

Two faults of one kind, both from folding a material's stages into one picture. `blendFunc GL_ONE_MINUS_DST_ALPHA GL_ONE` on a `tcGen environment` stage is a mask painted in the picture UNDER it: laid whole, a wall is a mirror (`ReflectionShare`). A sky whose stages add light fades to nothing under a full fog, so something must stand below it first: the fog's colour.

Neither shows in a score of mean colours. Draw every map in both looks at the same eye and read the pairs; 29 maps take about eight minutes at three at a time.
