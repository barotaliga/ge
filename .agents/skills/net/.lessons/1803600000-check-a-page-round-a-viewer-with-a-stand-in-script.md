---
title: Check a hub page round its viewer with a stand-in script, no web build needed
date: 2026-12-30
scope: engine/hub/watch.cpp, engine/hub/settings_page.cpp, engine/hub/style.cpp, engine/web
concepts: [hub, watch, theatre, fullscreen, settings-page, play-buttons, stand-in, playwright, viewer-files]
---

The page and the game meet in a few names on the canvas and `Module` (`data-w`, `data-h`,
`geConfig`, `geCommands`, `geReady`), so a page's buttons and sizes are checked without the game: give
`sehub` a viewer folder whose `<game>_viewer.js` is ten lines that draw the canvas's size, open the
page in headless Chromium, press, and read the box, the canvas and `Module` back. That takes seconds;
the web build takes six minutes and the game draws about a frame a second there. A real viewer
still has to be run once: it is the only proof that the game asks for the new size.
A page wears a game's look only when its content is laid out as `<content>/q1/id1/pak0.pak`.
