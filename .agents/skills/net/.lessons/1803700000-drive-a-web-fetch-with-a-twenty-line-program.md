---
title: Drive engine/web's browser code with a twenty-line program, not a game's viewer
date: 2026-12-30
scope: engine/web/finer_page.cpp, engine/web/fetch_files.cpp, engine/web/browser.cpp
concepts: [web, emscripten, cache-storage, second-visit, playwright, engine-web, finer]
---

`cmake --build build/web --target ge_web` takes under two minutes, and a `main.cpp` in scratch linked
to its libraries with `em++ -sJSPI` and `ge_add_web_viewer`'s options links in five seconds. Served
from http://localhost by a small Python server it is a secure page, so Cache Storage and WebCrypto
work; two pages in one Playwright context are a first and a second visit. Keep the steps of a fetch in
a class over callbacks (`FinerIo`), so everything but the promises is tested natively.
