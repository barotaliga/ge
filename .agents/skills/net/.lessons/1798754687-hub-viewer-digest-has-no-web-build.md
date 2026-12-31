---
title: The hub-viewer lab's digest is recorded with no web viewer built
date: 2026-12-31
scope: tests/digests/hub-viewer.txt, engine/hub/watch.cpp
concepts: [hub-viewer, digest, web-build, version-stamp, main-red]
---

The `hub-viewer` lab's pages carry the version stamp (`?v=`) of a viewer in `build/web/`, when one is
built there. CI has none, so a digest written after a web build is wrong for main, and precheck
(which builds the viewer first) reports a move that is not one. Move
`build/web/shooters_edge_viewer` aside, then `ge digest hub-viewer --write`; `previews/hub-viewer/digest.tsv`
shows a page 14 bytes longer when the stamp is in. The lab should be given no viewer folder.
