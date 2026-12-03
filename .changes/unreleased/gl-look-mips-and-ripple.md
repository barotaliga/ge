---
type: Changed
title: The OpenGL look builds its own mips and ripples liquids on a grid
---

With `vid_ref gl`, Quake and Quake II now shrink far textures the way a 3D card did (brightened first, then averaged four texels at a time) and ripple water, slime and lava corner by corner on a grid, each game with its own grid and reach, so distant walls and liquids look as they did in the games' OpenGL renderers.
