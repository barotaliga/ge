---
title: A full-colour game's install is read in place through its search path, never merged into one pack
date: 2026-12-06
scope: games/shooters_edge/classicenhance/source.cpp, games/shooters_edge/classicenhance/pipeline.cpp
concepts: [full-colour, pk3, search-path, files-textures, map-textures, face-picture, glow, read-in-place]
---

A full-colour game's packs run to hundreds of megabytes; copying or merging them into the cache
(what the palette games' pack stage does) doubles the player's disk for nothing. Open the install
as the game's own search path (`Source::files`), digest each pack one at a time for the cache's
key, and read the maps' face pictures with `map_textures`: the picture is the face as the modern
look draws it, a glow stage already ADDED into its colours and given again as glow bytes, so a
glowing fixture texture comes out pale by design, not by a bug in the enhancer. Check the source
column of a before/after sheet against `MapPicture::rgba`, never against the script's first file.
A stage that has no full-colour half yet is skipped with a note that says so, so a player's
`status` shows what is left rather than a stage that reports zero files.
