---
title: One hub lab links alone against the hub tests' libraries, in seconds
date: 2026-12-30
scope: engine/lab/labs/hub_pages_lab.cpp
concepts: [hub-pages, labs, link, slow-build, digest]
---

The `labs` executable holds every lab and takes the whole tree to build. To look at one hub page
while working on it, compile `engine/lab/main.cpp` and the lab's own file and link them with
`libge_lab.a` and the libraries of `ninja -t commands tests/tests_hub`'s last line, between
`--start-group` and `--end-group`. Precheck still runs the real one.
