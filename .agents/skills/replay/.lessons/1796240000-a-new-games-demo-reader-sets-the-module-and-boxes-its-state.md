---
title: A new game's demo reader sets the state's module and keeps its own state in the demo's box
date: 2026-12-02
scope: games/shooters_edge/client/demo.hpp, games/shooters_edge/client/demo.cpp, games/shooters_edge/CMakeLists.txt
concepts: [demo-format, client-module, demo-begin, demo-next, module-state, seek, copy, module-table]
---

`next_frame` asks `state.module` for the reader; a module's `demo_begin` that sets the format but
not `d.state.module` falls through to the single-player reader, which fails on the first byte with
a message about another format. Whatever the reader keeps between frames (a stream, a half-built
long string, last events) goes in `Demo::module_state` (`DemoModuleBox`, a `DemoModuleState` with
`clone()`): a seek copies the `Demo`, and state kept anywhere else is not copied with it. Hold it
with a test that copies the demo part way and plays both to the same digest. A module's first
client-side file is its row `<id>/client/<id>_module.cpp`; `se_module_table` lists a module in
EVERY table that names `module` as the row file, so the effects table names its own file
(`world_fx`) as the fifth argument, or the link asks for a row the module does not have.
