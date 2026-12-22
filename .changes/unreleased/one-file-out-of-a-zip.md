---
type: Fixed
title: One file is read out of a zip on disk as it is out of a pack
---

`vfs::read_from_pack` reads a zip (a `.pk3`) as well as a `.pak`, so a caller looking for a game's own start config finds it in an install made of zips. `vfs::read_zip_file` is the zip half on its own.
