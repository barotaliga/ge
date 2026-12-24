---
title: A skinned figure's head skin names its model
date: 2026-12-24
scope: games/shooters_edge/classic/figure_bones.cpp
concepts: [figure-bones, head, skin, atlas, cr-player]
---

The head's own skin (`head_<skin>.skin`) names the head's model with `md3_part`; the body's skin only names it as a fallback, and
a figure read by the body's alone comes out headless. Its surfaces share one sheet, so parts of one picture take one band of the
atlas (`join_parts`): a band each says "the atlas is full".
