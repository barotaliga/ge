---
type: Added
title: Rasterization rate maps on the Metal side path
---

On Apple GPUs the engine's Metal side device builds rasterization rate maps (a quality for each band of columns and rows), draws a mesh pass at those rates into a smaller image and spreads it back over the screen. It is refused with a reason on a GPU without them.
