---
type: Added
title: A TV node offers playlists to browse, each with a title and a description
---

`setv --playlists=<folder>` offers every playlist file in a folder (a `title:` line, a `description:` line, then a recording a line) to the node's viewers. The viewer's Playlists page (A, or the strip's Playlists button) lists them with their titles, descriptions and lengths; a playlist picked plays from its first recording to its last, so a whole match is watched map by map, and Back to live returns to the broadcast. Inside a playlist the address reads `#list=<id>&demo=<hash>&t=<seconds>`, so a link opens that playlist at that moment, and `#playlists` opens the page. A node may offer playlists with nothing on the air; a hub lists it as a channel and says how many playlists it has.
