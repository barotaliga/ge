---
title: What a world reads once for a look must be asked for again wherever the world is drawn, not on one path of the window
date: 2026-12-04
scope: games/shooters_edge/client/world/world_draw.cpp, games/shooters_edge/client/world/reload_watch.hpp, games/shooters_edge/client/window/main_asks.cpp
concepts: [reload-watch, stale-world, r-quality, look-crossed, demo, joined-match, reload-asked, pack-sky, own-sky]
---

A Quake III map's materials are read for one look (the classic picture's stages, or one picture
a surface for the modern frame). The window knew a look crossing made the world stale, but
asked it on one path only: the menu closing on its own server's map. A recording, a
match joined and `r_quality` typed in the console kept the old world, and `draw_world` then
drew a world read for the modern look through the classic branch of the renderer every family
shares: quarter size, crisp, no material stages. On the Mac it read as three bugs (square
texels, a sky of the wrong colour, "unfiltered" walls at quality 10 that were the classic
picture still showing).

**The rule:** a thing read once at load for a setting needs (1) the check where EVERY world is
drawn: `world_reads_differ` lists what a world is read with, and `asks_frame` asks
`world_reload_due` each frame for the window's own map, a server joined and a recording alike
(`render_words.reload_asked`, which both drawing paths consume), once the settings stand still
(`ReloadWatch`), guarded by the busy flag of THAT path's own loader (the other's may stand half
done for the whole of a recording); and (2) a frame that stays whole until the reload lands
(`draw_world` keeps the look the materials were read for). A lab holds the frame by changing the
setting under a made world and drawing again (`se-q3-world`'s `look-crossed`).

**`listen.server` and `listen.map` are not "a map is played":** Quake III's own game is a server
beside the window that it joins, so a word or a check that asks them says "No map loaded." in
the middle of q3dm1. Ask the map drawn (`remote.demo.state.map`, `bench.demo.state.map`, then the
window's own).

**Proving a reload in the window:** run a recipe under `strace -f -tt -e trace=openat` with
`GE_CLASSIC_CACHE` on a finished cache, and count the opens per second under
`textures/` and `textures-blueprint/`: one burst a reload, and which set was read.

**A second face of the same habit:** `world_options` sets `pack_sky` from `r_skies` for every
family, but a 46 map's own sky is played by the over pass on faces the frame leaves clear. With
`r_skies` off the frame drew the sky's bare picture there and the layers blended over it
(yellow on q3dm6). When a family draws a thing by its own pass, the shared option that would
draw it too is turned off for that family in `draw_world` (`materials_engine_sky`), and a lab flips the switch
and back and holds the frame the same (`skies-back`).

**How to tell a stale world from a filter bug:** stair-stepped EDGES of geometry mean the frame
is drawn small (`r_scale`), not that texels are unfiltered; two pictures at different quality
that are the same to the pixel mean the setting never reached the world.
