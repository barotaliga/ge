---
title: Take a browser feature away in Chromium to see what an older iPhone sees
date: 2027-01-02
scope: cmake/Web.cmake, engine/hub/watch.cpp
concepts: [hub, iphone, safari, jspi, asyncify, webassembly-suspending, wasmbinary, viewer, phone]
---

Safari before 27 has no JSPI, so the web viewer stopped there at `new WebAssembly.Suspending`. An init
script that runs `delete WebAssembly.Suspending; delete WebAssembly.promising` shows the same stop in
headless Chromium, and proves the `_older` build on a live match. Whether an iPhone's GPU takes the
pipelines is not shown by that: only a phone says.
Emscripten drops a `Module` name that is not in `INCOMING_MODULE_JS_API`, without a word: `wasmBinary`
was not in the default list, so every visit fetched the wasm twice. Count the requests for the `.wasm`
after an Emscripten upgrade.
