---
type: Fixed
title: See-through text and the crosshair stay put in made frames
---

The engine's frame maker (`engine/render/frame_interp.wgsl`) tells the 2D from the world by which
guess fits a pixel better, staying still or moving with the world, so text drawn over a moving wall
is not smeared and smooth walls lose the speckles they had.
