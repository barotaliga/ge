---
title: A guest game's files only add to the played game's, never replace them
date: 2026-12-23
scope: games/shooters_edge/classic/content/materials.cpp, games/shooters_edge/client/remix_entities.cpp
concepts: [cr-items, material-script, search-path, remix, skin-atlas]
---

Opening another game's packs under the played game's (`guest_sources`) is not enough for content read
as one text: a definition a guest's script repeats hid the played game's skies and lamps. Read each
game's scripts apart and add only the names the played game lacks (`MaterialBook::fill_in`).

- Look at the map itself in the picture, not only at the worn things: take the same eye with the
  setting off and compare the pair. That is how this was found; every test was green.
- A placeholder row for a missing model takes a one-pixel skin. A copy of a real one fills the atlas.
