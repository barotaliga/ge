---
title: Play the hub's page with the real packs on a software GPU by waiting, not by timing out
date: 2026-12-30
scope: games/shooters_edge/web, bot/squad/page_bots.cpp
concepts: [hub, play-in-browser, playwright, swiftshader, screenshot, page-bots, viewer-files]
---

`sehub --cfg=<file> --viewer=<folder>` (the web build's files and the paks linked into the folder)
plays a real map in headless Chromium with the `hub-viewer` lab's WebGPU flags. The first picture
takes about three minutes and later frames 5 to 15 s each, so give every screenshot a ten-minute
timeout, press a page's button with `element.click()` inside the page (Playwright's own click waits
for frames that do not come), and hold a key for 20 s. A hub cfg for this leaves the community's
addresses empty, so a trial asks nobody outside. The bots' lines are in the browser's console: they
say when a map is learnt and how long it took.
Destroy the match before the network its bots play on: a closing match still sends.

The page has the keys only after a click on its picture: a scripted TAB before it moves the web
page's own focus and proves nothing. A game with screens of its own (Quake II) needs its own look
checked on Play as well as on Watch: Play drew Quake's bar in it until someone looked.
