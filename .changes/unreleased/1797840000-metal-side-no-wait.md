---
type: Fixed
title: Frame generation and MetalFX upscaling no longer stall each frame on the Mac
---

The Metal side path no longer makes the CPU wait for the GPU after each command buffer. The game's renderer already waits on the side path's fence before it reads an image, so the CPU goes on to the next frame while the GPU interpolates or upscales. Only a read-back still waits, and a command buffer that fails on the GPU is reported by the next call.
