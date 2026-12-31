---
title: Hold a game's page files to a traced film over real folders, then film again from the named files alone
date: 2026-12-28
scope: games/shooters_edge/client/hud/page_files.hpp
concepts: [hub, content-pack, page-files, verification]
---

`strace -f -e trace=open,openat` on `se -demovideo` names every file a recording draws from only when
the packs lie unpacked: extract them into the taken-in game folder (`data/<id>/main`), with small
stand-in packs so the folder still opens. Real folders or hard links, never symbolic links: a linked
`scripts/` is not listed, every material falls back, and the trace looks complete while it lacks all
the pictures the scripts name. Then film once more from the named files alone: the two films are the
same bytes when nothing is missing.
