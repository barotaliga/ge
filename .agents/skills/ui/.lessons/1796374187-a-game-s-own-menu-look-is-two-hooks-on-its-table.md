---
title: A game's own menu look is hooks on its table, and its letters are cut from the sheet's ink
date: 2026-12-04
scope: games/shooters_edge/menu/own_look.hpp, games/shooters_edge/menu/game_menu.cpp, games/shooters_edge/q3/menu/q3_look.cpp, games/shooters_edge/q3/menu/q3_banner.cpp
concepts: [menu, own-look, menu-look, q3, proportional-font, banner, image-revision, lab]
---

A game module that draws its menus its own way sets `MenuTable::look` (`OwnLook`: `load` reads
its art through a find callback, `draw` lays a page out and answers the hit boxes, `figure`
says where the player page's figure stands). `GameMenu` keeps the rows, the keys and the mouse;
`menu_look modern` hands every page back to the shared view. What the first look on the seam
cost:

- **Lay out and draw in two steps** (`layout_q3`, then `draw_q3`): a test reads the layout
  with no art, and the hit boxes are the layout's own rectangles.
- **A proportional letter sheet with no table in the pack is cut by its ink**: each row is
  told its letters, and its runs of covered columns are those letters; a letter in pieces has
  its two nearest runs joined, and letters that touch part where the widest run's ink is
  thinnest (`cut_letters`). Test the cutter on a drawn sheet, never on the pack.
- **A picture whose pixels change keeps its address, so bump `Image::revision`** or the
  window's pass keeps the old upload (the banner's flames stood still until then).
- **A picture drawn on the CPU each frame is capped** (the banner: 640 wide at most, 30 times
  a second, the row walked by increments): the first draft took 65 ms a frame, this one 7.5.
- **A lab of a look takes a fixture when no pack is given**, so its smoke digest holds in a
  checkout with no game, and `Det::measured` when it reads the player's packs.
