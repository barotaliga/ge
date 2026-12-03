---
title: Prove a content row by opening every file of the real install, not a sample
date: 2026-12-02
scope: games/shooters_edge/labs/content_open_lab.cpp
concepts: [content-open, content-scan, real-packs, refused, tag-only-model, backslash, misc-model]
---

The fixtures for a new content row passed on the first run and said nothing about the game's own
files. Opening all of them through the shared calls (`labs content-open --basedir=<install>
--game=<id>`, two minutes on a full game) and scanning what its maps name (`labs content-scan`)
found in one pass what no fixture had: ten models that hold a tag and no surface and are refused,
models whose surfaces name a script's material or nothing where a picture file was assumed, maps
that write a sound's folders with a backslash, and `misc_model` entities whose models the map's
compiler drew in and the packs never shipped (read as 66 missing models). Run both labs on the
player's own install before calling a row done; put each refusal either in the row's fix or in
the next row's file by name. A count that is not "all" needs a sentence saying whose it is.
