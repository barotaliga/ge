---
title: What a world reads once for a look must be asked for again wherever the world is drawn, not on one path of the window
date: 2026-12-04
scope: games/shooters_edge/client/world_draw.cpp, games/shooters_edge/client/main.cpp
concepts: [world-stale, look-stale, r-quality, look-crossed, demo, joined-match, reload-asked, pack-sky, own-sky]
---

A Quake III map's materials are read for one look (the classic picture's stages, or one picture
a surface for the modern frame). `world_stale` knew a look crossing made the world stale, but
the window asked it on one path only: the menu closing on its own server's map. A recording, a
match joined and `r_quality` typed in the console kept the old world, and `draw_world` then
drew a world read for the modern look through the classic branch of the renderer every family
shares: quarter size, crisp, no material stages. On the Mac it read as three bugs (square
texels, a sky of the wrong colour, "unfiltered" walls at quality 10 that were the classic
picture still showing).

**The rule:** a thing read once at load for a setting needs (1) the check where EVERY world is
drawn (`look_stale` feeds `render_words.reload_asked`, which both the recording's and the
server's paths already consume), guarded against a load in flight so one change asks once, and
(2) a frame that stays whole until the reload lands (`draw_world` keeps the look the materials
were read for). A lab holds both by changing the setting under a made world and drawing again
(`se-q3-world`'s `look-crossed`).

**A second face of the same habit:** `world_options` sets `pack_sky` from `r_skies` for every
family, but a 46 map's own sky is played by the over pass on faces the frame leaves clear. With
`r_skies` off the frame drew the sky's bare picture there and the layers blended over it
(yellow on q3dm6). When a family draws a thing by its own pass, the shared option that would
draw it too is turned off for that family in `draw_world`, and a lab flips the switch and holds
the frame the same (`skies-off`).

**How to tell a stale world from a filter bug:** stair-stepped EDGES of geometry mean the frame
is drawn small (`r_scale`), not that texels are unfiltered; two pictures at different quality
that are the same to the pixel mean the setting never reached the world.
