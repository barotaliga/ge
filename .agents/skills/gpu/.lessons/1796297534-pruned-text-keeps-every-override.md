---
title: A module pruned to an entry point keeps every override, because a pipeline may set any of them by name
date: 2026-12-03
scope: engine/shader/reach.cpp, engine/gpu/pipeline.cpp
concepts: [wgsl, override, pipeline-constants, pruned, shader-cut, entry-point]
---

`shader::pruned` drops the declarations an entry point does not reach, but never an `override`:
a pipeline descriptor's constants are matched by name against the overrides the MODULE declares,
and one that names an override the text no longer has fails the pipeline's validation, even
when the entry never read it. Passes share one constants list between a module's pipelines, so
dropping an unread override would break the pipeline that did not need it. The same reader
counts a name as a use wherever it stands (except after a `.` or where it is declared), so a
pruned text can hold too much and never too little; every engine shader's entry points compile
pruned in `make shaders-check`, and a failure there with the whole text compiling means
`engine/shader/reach.cpp` split a declaration wrongly.
