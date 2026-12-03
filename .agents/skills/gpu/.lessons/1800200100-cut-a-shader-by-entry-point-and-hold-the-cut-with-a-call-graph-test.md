---
title: Cut a big shader by look into entry points, a stage struct a look, and hold the cut with a test on the call graph
date: 2026-12-03
scope: genres/brush/app/bsp.wgsl, genres/brush/app/bsp_draw.cpp, tests/brush_bsp_shader_test.cpp
concepts: [entry-point, pipeline-variant, shader-size, call-graph, reach, budget, vertex-outputs, look, tint, spirv]
---

- The shader compiler emits only the functions an entry point reaches, so a pipeline a LOOK is an
  entry a look: the brush world's one fragment entry (107 functions) became `fs_lit` (92),
  `fs_modern` (113), `fs_gl` (46) and `fs_soft` (55), with a see-through entry each. Write each
  look's `shade_*` as its own function over shared helpers; do not branch on the look inside one.
- A fragment entry must take exactly what its vertex entry returns, so each look has its own
  stage struct (`ModernIo`, `GlIo`, `SoftIo`) and its own vertex entry over one shared `vertex()`.
  Inside, every helper takes one carrier (`Frag`) that each entry fills from its struct, a value
  its look does not pass set to 0: helpers stay one copy, and no vertex stage writes a value its
  fragment stage drops.
- A helper that branches on the look at run time (the sky's filter reads the OpenGL look's gamma
  whichever look draws it) keeps the other look's function in every pipeline. The test's lists say
  which functions are one look's alone; a function that turns out shared is taken off the list,
  with a line saying who else calls it, or split.
- The guard is a test on the EMBEDDED text (what the GPU's compiler is handed, comments and
  indents gone): every `fn`, the names followed by `(` in its body, the closure from each entry.
  It fails on another look's function, on an `override`, and on an entry past its budget of
  bytes. A name before `(` can only make the reach too wide, never too narrow.
- Measure before you cut: resolve the `#include`s, then `tint --format spirv --entry-point <e>`
  on the resolved file gives each entry's SPIR-V size (the file must end in `.wgsl`), and the
  same walk gives its functions and bytes. Put the table in the row's file.
- Prove the cut changed nothing: the same lab views before and after in every look, the PNGs
  compared byte for byte (`cmp`), not by a score. 41 of 41 here.
- Pipelines are compiled as they are added, on the device's threads: seven smaller pipelines
  where there were two large ones cost the load the same wall time on the software GPU. A lab
  metric round the load's adds and `finish` (`gpu-bsp`'s `load.pipelines.ms`) says so.
