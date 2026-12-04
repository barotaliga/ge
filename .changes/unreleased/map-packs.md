---
type: Added
title: Map packs: a map and its files in one archive
---

A map can ship as one file: `maps/<name>.pak` (or `.pk3`, `.pkz`, `.zip`, `.7z`, `.rar`, `.tar.gz` and the other archives the game reads) beside where the map would be, holding the map and the sounds, models, sky and light it needs, pathed from the game folder. Every game opens it with its map. `secli map pack <name>` builds one from a loose map and the files it names, and `secli map pack --all --remove-loose` repacks a whole maps folder. A server playing a map out of its pack still sends other clients the map and its files one by one; our own client is told the pack and fetches that one file. `cl_map_pack 1` keeps a map fetched file by file as its pack.
