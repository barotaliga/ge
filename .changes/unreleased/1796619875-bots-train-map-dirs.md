---
type: Added
title: secli bots train --map-dirs finds maps the install lacks
---

`secli bots train --map-dirs=<folder>[,<folder>]` searches folders and their subfolders for a map the game's install lacks, as `<name>.bsp` or an archive of any kind the engine reads named for it (`.pak`, `.pk3`, `.zip`, `.7z`, `.rar`, `.lzh`, `.tar.gz`, `.bsp.gz` and the rest), so recordings of custom maps train from a downloaded collection of map zips without installing them.
