---
type: Added
title: vid_framegen shows MetalFX's made frames in Shooter's Edge's window
---

`vid_framegen 1` (off by default, held off in classic mode) makes Shooter's Edge's window show a frame made by MetalFX's frame interpolator between every two the game draws, on Apple GPUs with macOS 26: every world draws into the shared image, the made frame is presented and the drawn one half a frame later. Elsewhere, with HDR or with `vid_sidepresent`, one log line says why it stays off (M105i).
