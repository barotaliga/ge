---
type: Added
title: Quake II and Quake III Arena get the server's version of a map from the web too
---

Joining a Quake II or Quake III Arena server that plays another version of a map than yours now fetches the server's version, from the server when it hands it out and else from your map sites (`cl_map_sources`), as QuakeWorld does. It is kept beside your copy, which is never replaced and is read again once you leave. Each game has its own list of map sites, and an address with `%m` in it is asked with the map's name in that place. When nobody has the version, the game says so and what you can do.
