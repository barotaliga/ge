---
type: Changed
title: The sky's stars and moon are worked once, not at every map load
---

The star cells, the moon's face and its mips, and the moon maps are made once a process (the stars and moon maps early, on the renderer's bake thread), so a map's load in the modern look only uploads them: the `sky.stars_moon` step drops from about 140 ms to a few ms on every load after the first. The picture is unchanged.

`render::FarLandBuild` builds the far land's mesh on a thread of its own, so a game's load can start it as soon as it knows the site and take it where it first draws it, while the rest of the load runs beside it (the same mesh, bit for bit).
