---
type: Added
title: A TV node offers the demos of an Internet Archive item or a GitHub repository
---

`setv --source=archive:<item>` (or an archive.org address) or `--source=github:<owner>/<repo>` lists the recordings kept there and offers them to the node's viewers as playlists to browse, one a folder. A Dzip or zip archive of thousands of demos is read by its directory alone, and each recording is fetched only when a viewer first picks it, as its own range of the archive, then kept in a cache folder (`--cache=<folder>`) for the next viewer and the next run. A link into such a playlist keeps working after a restart.
