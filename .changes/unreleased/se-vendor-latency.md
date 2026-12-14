---
type: Added
title: Shooter's Edge uses Anti-Lag 2 and Reflex on Direct3D 12
---

With one frame in flight (`vid_framelatency 1` or `vid_lowlatency 1` or `2`), Shooter's Edge asks AMD's or NVIDIA's driver to start each frame just in time before it reads the player's input, on GPUs and backends that have it. The log says at startup which mode was found, or why there is none.
