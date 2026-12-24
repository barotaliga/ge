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
- For the worn things themselves it is the other way round: the played game's script can hold a name
  left over from the technology they share, whose pictures it does not ship, and a guest's script of
  the same file name was passed over whole. Read what is worn by its own game's book first
  (`rtcw_worn_materials`); a white or grey item is the sign.
- A map of the guest's has two rule books: the played game's scripts are read by the played game's
  rules and the guest's by the map's game's, from the guest's own sources, so a script file name both
  games have is read twice (`open_materials`' `guests`).
