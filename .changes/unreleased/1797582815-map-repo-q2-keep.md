---
type: Added
title: Quake II servers fetch maps from repositories; a cap on the maps a server keeps
---

A Quake II server with `sv_map_repo` set now changes to a map it lacks by fetching it from the repositories, as QuakeWorld's does, and tells our clients the repositories so they fetch the map themselves (`cl_map_repo`). `sv_map_repo_keep` caps, in megabytes, the maps a QuakeWorld or Quake II server keeps from repositories: past it, the least recently played are removed. A player's own QuakeWorld recording exported from a multiview recording no longer lists watchers and empty slots as players, which crashed the original QuakeWorld program.
