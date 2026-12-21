---
type: Added
title: Frame generation reports the Metal side path's GPU time
---

Frame generation now reads how long the Metal side path's work (the MetalFX interpolation) takes on the GPU, which the game renderer's own GPU timing doesn't include. It keeps the last frame's value for the window to judge by and logs the mean every 600 frames. Profile zones now split the hand-over of the shared images, the interpolation, and the side path's record and commit.
