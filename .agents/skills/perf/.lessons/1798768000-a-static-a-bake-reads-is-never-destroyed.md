---
title: A static object that holds memory and is read by a bake is never destroyed
date: 2027-01-01
scope: engine/core/parallel.cpp engine/blueprint/reader.cpp
concepts: [parallel_bands, static, destructor, exit, use-after-free, background-thread]
---

A game's background thread may still be in `parallel_bands` while `exit` destroys the statics. A
function's static that owns heap memory is then freed under it: `static const T& one = *new T(...)`
keeps it. Plain tables (arrays) need nothing. To test the end of a program without a race, give the
test file a namespace-level object whose destructor does the work and calls `_Exit(1)` on failure:
it goes after every function's static (`LastAct` in `tests/blueprint_reader_test.cpp`).
