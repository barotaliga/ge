---
title: A game's look on a hub page needs a selector stronger than the reader's light or dark choice, and one page can hold several looks at once
date: 2026-12-26
scope: engine/hub/skin.cpp, engine/hub/style.cpp, engine/hub/pages.cpp
concepts: [hub, skin, look, css, specificity, light-dark, glyph-sheet, title, colour-codes]
---

`:root[data-look]` (light or dark) outranks a plain `.skin` rule, so a worn page kept the plain
colours: write the skin's colours as `html.skin.s-<game>[class]`. The front page shows servers of every
game, so a card or row carries its own `skin s-<game>` and an opaque panel; only a page about one game
wears the look whole. Names drawn in the game's letters are pictures: keep the text in `aria-label`, and
write the page's `<title>` with `said_name`, or the browser's tab shows the colour codes.
Look at the pages with real art before believing the CSS: the string tests passed on every one of these.
