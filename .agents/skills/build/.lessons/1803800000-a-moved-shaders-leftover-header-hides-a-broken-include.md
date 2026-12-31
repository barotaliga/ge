---
title: After moving folders, build once from an empty folder: a leftover generated header hides a broken include
date: 2026-12-31
scope: cmake/Wgsl.cmake
concepts: [move, rename, gen, generated-header, wgsl, leftover, clean-build, ge_embed_wgsl, merge-queue]
---

`ge_embed_wgsl` names a shader's header in `build/<preset>/gen/` by the shader's path below `engine/`, `genres/`,
`kits/`, `games/<game>/kits/` or `games/`. A kit moved to a new root got a new header path while its sources
still included the old one, and every local build passed: the header made before the move was still in `gen/`.
The merge queue, building from nothing, failed on the first file.
A move of directories is proven only by a build from an empty build folder (`rm -rf build/debug`; the compiler
cache keeps that short), with `-DGE_FALL_LINE=ON` once when it touches a kit of Fall Line.
