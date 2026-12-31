---
title: The modern menu's rows are shared, and a game's look must honour shown, headings and why
date: 2026-12-31
scope: games/shooters_edge/menu/modern, games/shooters_edge/menu/classic_view.cpp
concepts: [menu-modern, menu, rows, headings, simple-advanced, table]
---

A row goes in `menu/modern/*_pages.cpp`, never in one game's page: a game hands in only what is its
own (`MenuTable::modern`: rows, `without`, `keep`, `keys`). A look that draws the tree skips a row the
page hides (`menu.shown`), draws `head_...` labels as headings, and gives a held row its reason
(`why`) in place of a value or a slider's track. The built table owns its strings, so whatever
changes `menu_modern` sets `Host::table` before anything reads a row. `classic_art.hpp` is included by
about 700 files: put a new field somewhere narrower when there is a choice.
