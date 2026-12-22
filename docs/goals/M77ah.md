Status: done
Milestone: **A map's pictures read by its own game's rules**: the modern look, the live map and classic enhance read a 46 map's material scripts as the game the map belongs to does, as the classic picture already did
Exit: `content::map_textures(..., light_played, reads)`; `parts::material_reading` (the content row's rules, then the adapter's own changes) for every read of a game's materials; Return to Castle Wolfenstein's terrain, branches, fences and webs with their pictures and their holes in the modern look
Labs: none new (`se-rtcw-world`'s modern shots show it)

**Built (2026-12-22).** The modern look draws one picture a surface, made by
`content::map_textures`, which read the scripts by the first rules whatever the map's game. A
material that only the second generation's rules find or take came back with no picture (the scene's
check, over all of a map's blended terrain) or as its plain picture file (a branch or a fence drawn
solid). `map_textures` now takes how the scripts are read, and every caller that knows the map's
game says so: the world read and the adapters by `parts::material_reading`, the live map's plate and
classic enhance's texture and light stages by the content row.

Next: M77aj (terrain at its own texture scale, its two pictures mixed by the map's corners).
