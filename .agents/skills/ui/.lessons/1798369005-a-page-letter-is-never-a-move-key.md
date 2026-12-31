---
title: A page's letter key is never W, A, S, D or R
date: 2026-12-27
scope: games/shooters_edge/menu
concepts: [menu, keys, letter, main-menu]
---

`engine/platform/menu_keys.hpp` reads W, A, S and D as the moves and R as "ask again" on every page,
so a page that takes one of them as a letter does two things at a press. A test that sets
`MenuInput::letter` by hand never sees it. A page's letter also reaches it only when it is in the
list `client/window/main_menu.cpp` hands `menu_keys`: add it there, and check it is free first.
