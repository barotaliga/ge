---
title: Try what a page and its viewer say to each other with a viewer of twenty lines, built by the build's own emsdk
date: 2027-01-01
scope: engine/web, engine/hub
concepts: [hub, viewer, stand-in, wasm, emsdk, page-follow, chromium, em-config, cache]
---

A new call between a hub page and the web viewer (`engine/web/browser.hpp`) is tried end to end in
half a minute: a `main` that loops over the new calls and `emscripten_sleep(16)`, linked by `em++`
with `engine/web/*.cpp` and the web build's engine libraries, served by a small hub as the game's
viewer, and driven by Playwright (click, tap, `focus` and Enter). No game and no software GPU.

Use the same `em++` path and `EM_CONFIG` as `build/web` does. The compiler keeps one cache beside itself
and CLEARS it when the config names another path to the same files (a worktree's symlink), which
pulls the headers from under a build running next to it.
