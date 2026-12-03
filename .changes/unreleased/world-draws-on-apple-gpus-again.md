---
type: Fixed
title: Maps load again on Apple GPUs
---

A map's world failed to load on Apple silicon (the game closed with a shader compiler error) after the OpenGL look's mips and ripple were added. The world now draws through one pipeline, which Apple's compiler builds.
