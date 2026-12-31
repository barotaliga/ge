---
title: The two checksums in a server's map refusal come in either order, and a free build answers to one of them; try both
date: 2026-12-30
scope: games/shooters_edge/games/q1/net/qw_client_maps.cpp, games/shooters_edge/hub/map_fetch.cpp
concepts: [map-checksum, map-version, refusal, hub, play-here, qw, free-maps]
---

"does not match (maps/dm4.bsp), 5 != 7/9" names the server's first and second checksums, but the
original server prints them in one order and ours in the other. A free build of a released map
stands for the second only. Code that asks for ONE version by a number tries both.
To try the hub's side alone, no page is needed: `sehub --viewer=<folder with id1/pak0.pak>
--archive=<dir> --map-backends-q1="<sites>"`, then ask `/content/map/dm4-v9c6fe4bf.files` twice
(202 while it fetches, then the list).

The whole page in a browser with no GPU: Chrome cannot make the canvas's shared image there and drops
the device at the first picture (`Device was destroyed`), which shows only when the world is built
again. In an init script, give `GPUCanvasContext.prototype.getCurrentTexture` a plain texture of the
configured device, beside the empty `submit`, and the page joins, is refused and plays to the end.
