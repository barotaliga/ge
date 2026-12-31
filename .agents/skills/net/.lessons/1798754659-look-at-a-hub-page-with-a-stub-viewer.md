---
title: Look at a hub page with a stub viewer
scope: engine/hub
concepts: hub page screenshot stub-viewer playwright side-panel navigator-gpu
date: 2026-12-31
---

A change to the page around the picture needs no web build: give `sehub --viewer=<dir>` a two-line
`shooters_edge_viewer.js` that clears `#viewer-status` and a four-byte `.wasm`, stub `navigator.gpu`
in the browser before the page loads, and dispatch the viewer's page events (`gamelog`,
`gamescores`, `gamesound`) from the test. A tenth of a minute a look, in every game's own skin.
