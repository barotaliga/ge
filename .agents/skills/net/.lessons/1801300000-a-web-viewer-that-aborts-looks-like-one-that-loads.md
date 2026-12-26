---
title: A viewer that aborts in the page looks like one still loading; read the browser's console before the network, and never start a thread that waits in code the web build runs
date: 2026-12-26
scope: engine/web/inline_threads.cpp, engine/hub/watch.cpp, cmake/Web.cmake
concepts: [web-viewer, std-thread, std-async, abort, loading, crash, hub, headless-chromium]
---

"Loading dm4" stood for ever on a hub whose relay was sending data: the wasm had aborted 0.1 s after
that line, at the first `std::async` of the map's load (a web build has one thread, and Emscripten's
C library refuses a new one). No native test sees it, and `hub-viewer` only where it draws. Drive
the page in headless Chromium and print `console` and `pageerror` first: `Aborted()` ends the guessing.
Since then a thread's work runs inline in a web build; a worker that waits to be woken still cannot
run there and stops the viewer with a line that says so.
Headless Chromium draws the world only with `--disable-dawn-features=tiered_adapter_limits` (its software
adapter otherwise offers 16 sampled textures), and its canvas presents black there: hand the game an
own texture from a hooked `getCurrentTexture` and read that back; the first frame takes a minute or more.
