---
title: A file written beside a game's own goes through kept_path, and a new writer is easy to miss
date: 2027-01-01
scope: games/shooters_edge/classic/content/game_homes.hpp
concepts: [game-homes, kept-path, se-folder, writes, search-path]
---

`SearchPath::folder` and `<basedir>/<game>` are the player's own install: read only. Anything written
there (a log, a ban list, a download, a mod's file) takes `content::kept_path(...)` first, and is read
back through the search path, which mounts `se/<folder>` over `<folder>`. To prove a change, run the
program in a trial (`XDG_DATA_HOME`, `XDG_CACHE_HOME`), then `find <install> -newer <mark> -type f`:
nothing outside `se/` may show.
