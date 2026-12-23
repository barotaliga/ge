---
title: A network for old textures learns from surfaces the engine paints, so it needs no picture of anyone's
date: 2026-12-23
scope: engine/blueprint/painter, engine/blueprint/train, engine/blueprint/reader.cpp
concepts: [training, painter, reader, synthetic, licence, learning-rate, critic, coarse-to-fine]
---

No old texture has its large original, heights and materials, so invent both: paint a surface large with
everything known, light it, shrink it, dither it, and teach the way back. What the exam pictures show
the reader getting wrong is fixed by a new motif in the painter, not by a rule after the reading.
Three things cost a run each. Without normalisation layers a rate of 1.2e-3 leaves the colour
no better than plain enlarging for thousands of steps: start at 5e-4 or below and watch `plain`.
Drawing the fine sizes from scratch wastes the coarse ones: let each size add what the one
before left out. A critic for crispness combs every face with a pattern within 700 steps: sharpen
lines afterwards instead.
