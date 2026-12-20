---
type: Added
title: Frame generation's frames shown in the window
---

`render/frame_gen.hpp` takes the finished frame and its depth and motion to MetalFX's frame interpolator on Apple GPUs and shows the made frame, then the drawn one, in the window's surface texture, so a window can show twice the frames the game draws (M105i).
