---
title: An end that opens a page fires every frame until something plays again
date: 2026-12-04
scope: games/shooters_edge/client/tv_program.cpp
concepts: [tv, playlist, playlists-page, end-of-recording, overlay, key-collision, web-viewer]
---

A viewer's own playlists (picked from a page, watched to the end) beside the broadcast's.

What cost a round here:

- **The player says `end` on every frame after a recording's last.** A handler that opens a page
  at the end of a list (and sets its cursor) runs again each frame and takes the cursor back from
  the viewer's keys. Latch it (`at_end`), and clear the latch when something is played again.
- **An overlay's key is checked against the demo player's own first.** P pauses there; the page
  took A. Read `demo_playback.hpp`'s key table before giving an overlay a letter, and give the
  strip a button for it, since a browser's visitor finds a button before a key.
- **A node with nothing on the air still needs a world to draw.** The viewer has no picture
  until a recording opens, so a page alone is a blank canvas: start the first playlist under the
  page instead of waiting for a pick.
- **Decide what to open once every answer is in.** Two asks (what is on the air, what there is to
  browse) come back in either order; a start chosen on the first answer opens the broadcast and
  then a link's playlist over it. Wait for both, then choose once (`started`).
