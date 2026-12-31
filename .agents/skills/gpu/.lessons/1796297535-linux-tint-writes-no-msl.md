---
title: The container's Tint has no Metal writer, so a shader's MSL is first made on a Mac
date: 2026-12-03
scope: cmake/Wgsl.cmake, engine/cli/ge/shader.cpp
concepts: [tint, msl, metal, shaders-check, spirv, macos]
---

`tint --help` lists the writers a build has on its `--format` line: the Linux archive's are
`none|wgsl|ir|spirv|spvasm|glsl`, the macOS archive's is Metal's. `ge shader check` (what `make
shaders-check` runs) reads that line and compiles to SPIR-V where it can and to MSL where it
cannot, so the container never produces the Metal text of a shader or of one of its sets: a
fault in Tint's Metal writer, or in Apple's compiler behind it, shows first on main's macOS row
or on the Mac. When a shader's sets change in a way that could matter there (a new `#if` round
a binding, a new set), ask for the macOS row on the pull request (the `full-ci` label) rather
than waiting for main.
