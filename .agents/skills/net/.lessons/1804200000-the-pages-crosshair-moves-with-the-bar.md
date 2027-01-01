---
title: The crosshair and the view over the status bar share one rise, kept from the frame before
date: 2027-01-01
scope: games/shooters_edge/client/tv/watched_player.cpp, games/shooters_edge/web
concepts: [crosshair, view-rise, shift-y, status-bar, hub, watch, page, aim]
---

`FrameView::shift_y` lifts the picture half the status bar's height, and the layout lifts the
crosshair by `hud.layout.view_rise`, which `view_over_bars` works out AFTER the layout is drawn. So a
page that zeroes `view_rise` at the start of a frame draws the crosshair at the screen's middle while
the shots' point is above it. Leave it as it is between frames; zero it only where no bar stands (an
intermission, a game's own bar). Anything that draws the world with `shift_y` has the same pair.
