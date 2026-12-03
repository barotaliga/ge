---
title: A pipeline specialised by an override is new code to a GPU's compiler, and may fail where the full one builds
date: 2026-12-03
scope: genres/brush/app/bsp.wgsl, genres/brush/app/bsp_draw.cpp, engine/gpu/pipeline.hpp
concepts: [override, constant, pipeline-variant, metal, apple-silicon, compiler-crash, dead-branches, entry-point, bisect, needs-mac]
---

- An `override` constant does not remove code from what a GPU's compiler is handed: the shader
  compiler substitutes it and keeps the dead branches (`if (false) { ... }`), so the "lean" copy's
  generated source held all 115 functions of the full one. What it does drop is every function no
  entry point reaches: cut a shader by ENTRY POINT (or by text), never by a constant.
- The folded copy is laid out anew by the GPU's own compiler. Apple's (M3 Max) aborted in its
  code generator (an instruction it could not encode) on the world's folded copy after three
  lines were added to a function both copies hold (`classic_sky`: a `var` set from one uniform,
  then set again under an `if` on another), while it built the full pipeline and the see-through
  one from the same module. Taking those three lines out made the folded copy build; nothing
  about them is wrong. Nothing in the container can meet that: lavapipe, Tint offline and the
  hosted macOS runners all pass.
- Dawn's error for a failed Metal pipeline prints "from vertex MSL:" and then BOTH stages'
  sources; the heading does not say which stage failed. Three pipelines that share one vertex
  function and differ in the fragment's constant: it is the fragment.
- A world whose pipelines do not all build does not load: an optional, faster copy of a pipeline
  is a second chance to fail on every GPU. Count what it saves (here 3% of one pass) against that.
- Finding it: `git bisect start <bad> <good> -- <the shader's directory>` on the Mac with
  `labs gpu-bsp --smoke 2>&1 | grep "render pipeline .* failed"` as the test took minutes.
