---
title: The page's controls and the game's play bar share one row
scope: engine/hub
concepts: [hub, play-bar, playbar, tools, overlay]
date: 2027-01-01
---

Only the link to the installed game stands under the hub's picture: a new button goes into `picture_tools`
(`engine/hub/picture_buttons.cpp`). The bar is drawn by the game in the canvas and the buttons are
the page's, so each tells the other: `ui::play_bar_page().keep` is the share of the row the buttons
take, and the `playbar` event says where the row is and whether it shows. To look at it with a stub
viewer, dispatch `playbar` with `{shown, row: 4.3, over: 10.1}` and add the class `drawn` to `#viewer`.
