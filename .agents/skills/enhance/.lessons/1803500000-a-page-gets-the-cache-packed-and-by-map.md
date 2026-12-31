---
title: A hub's page gets the cache packed small, by map, never the cache itself
date: 2026-12-30
scope: games/shooters_edge/hub
concepts: [hub, finer-files, packed-picture, cache, web-viewer]
---

- The cache keeps pictures unpacked (hundreds of megabytes a map). A page gets the map's own files
  as `classic/enhance/sent.hpp` packs them: dm2 about 8 MB, q3dm17's textures 10 to 15 MB.
- A page holds the packs in part, so the cache's key (the packs' bytes) cannot be worked out there:
  `content_cache` looks for `sent/<game id>/` first.
- The page's own letters (`client/hud/page_letters.hpp`) fill in what the hub has not sent; what came
  is never written over by them.
- A new kind of picture in the cache reaches the pages only when `hub/finer.cpp`'s `finer_names`
  leads to it.
