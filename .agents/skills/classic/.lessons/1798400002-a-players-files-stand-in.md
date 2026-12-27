---
title: A player's own picture is asked for by its place, before any cached copy
date: 2026-12-27
scope: games/shooters_edge/classic
concepts: [own-textures, stand-in, texture-pack, search-path, enhanced-cache]
---

- One finder for every game (`content/own_pictures.hpp`): the caller says the name and the places it
  may lie in; packs in `textures/` are listed once a search path (`SearchPath::own_shelf`), so a map
  with a hundred names asks no disk a hundred times. A new game's opener calls `own_picture` and adds
  no list of folders of its own.
- A full-colour game's packs hold pictures by the very names a player uses. Only a loose file or a
  pack inside `textures/` counts as theirs there (`own_stands_in`); the game's own files keep their order.
- Whoever reads the enhanced cache asks first whether the picture is the player's (`MapPicture::own`,
  `open_picture`'s `own`), or yesterday's enhanced copy hides today's picture.
- The enhancer reads the game with `own_shelf` null: it must never enhance a player's file into the
  pack's cache, which is keyed by the packs alone.
