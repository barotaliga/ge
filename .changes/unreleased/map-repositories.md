---
type: Added
title: Map repositories
---

A server can keep its maps in a map repository instead of on its own disk. Set `sv_map_repo` to one or more GitHub repositories or web addresses laid out by game folder (`<game>/maps/<map>.bsp` or `.pak`, or `<game>/package/<map>/` with the map and its files), and a QuakeWorld server fetches a map it lacks the moment it is asked for: by the console, the rotation or a vote. The match goes on while it comes, the players are told, and they get the repository's address to fetch the map themselves. Our client does that on its own when it joins (`cl_map_repo`), and any other client is still sent the files by the server. A map that carries its sounds and models as a zip on its own end is read as one file too.
