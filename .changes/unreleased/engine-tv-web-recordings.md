---
type: Added
title: A TV node serves recordings straight from the web
---

`engine/tv` reads an archive item, a GitHub repository or a hub as a source of recordings: it lists them (with bundles opened by byte ranges), groups them into playlists by folder, and fetches a recording the first time a viewer asks for it, checked by its hash and kept in a cache folder. Any game plugs in its recording endings and bundle formats.
