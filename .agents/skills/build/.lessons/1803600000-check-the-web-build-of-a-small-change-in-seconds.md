---
title: A small change is held to the web compiler by its own commands, not by ninja
date: 2026-12-23
scope: tools/, CMakePresets.json
concepts: [web, emscripten, merge-queue, compile-commands, fast-check]
---

`ninja -C build/web <objects>` waits for thousands of steps of libraries first. With `build/web` configured
once and the emsdk's environment sourced, run the reached files' own lines of
`build/web/compile_commands.json` with `-o` sent to a scratch file: 36 files took under a minute. Reached means
every source that includes a changed header, at any depth. It catches what the queue's `web` job refuses.
