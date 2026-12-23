---
title: A faint shade is lost in the lab's stone and crevices; look at it on plaster with occlusion off
date: 2026-12-23
scope: engine/lab/labs/detail_view.cpp, engine/lab/labs/detail_moving_lab.cpp, engine/detail/shades.cpp
concepts: [shade, blob-shadow, occlusion, tone, picture, covered-face, hidden-face]
---

The first picture of a figure's shades on the steps looked the same with and without them, though
the ground was up to 35 levels darker: bright light on the tone's shoulder, the joints' pattern and the canvas's own
crevice darkening hid it. `Canvas::occlude = 0`, a low light and one plain material (`plaster`)
show it; a difference times five settles whether anything was drawn at all.

A face that is only partly under another (a step's top running on beneath the next step) must be
kept: testing its middle alone dropped the strip that shows. Drop it only when its middle and
every corner are covered; the depth test hides the rest.
