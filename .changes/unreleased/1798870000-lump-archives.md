---
type: Added
title: IWAD and PWAD archives on the search path
---

`vfs::SearchPath` mounts lump archives beside packs and zips: the last lump of a name wins, a later archive wins over the one below, and `lumps_between` and `lump_group` answer for lumps between markers and after a level's. `read_palettes` and `read_light_rows` read palette sets and light tables of any count.
