---
type: Added
title: Shaders are cut by feature, and ge shader measures them
---

A shader can name what varies between looks or games as features and wrap each one's text in `#if` blocks. A pipeline's module is made from the text with only its own features' blocks, pruned to what its entry points reach, so a GPU's compiler is never handed another look's code. `ge shader sizes` lists what every shader entry point reaches against its `#budget`, `ge shader cut` prints the text a pipeline gets, and `make shaders-check` compiles every set a shader declares.
