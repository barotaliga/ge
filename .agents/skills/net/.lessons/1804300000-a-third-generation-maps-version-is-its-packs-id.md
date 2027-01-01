---
title: A third-generation map's version is its pack's id, and a fetched version must be shut when its server is left
date: 2027-01-01
scope: games/shooters_edge/net/gen3_remote_versions.hpp, games/shooters_edge/net/window_words.cpp
concepts: [map-version, pack-id, version-pack, shut-packs, map-sites, mount-order]
---

QuakeWorld and Quake II state a map's checksum; Quake III Arena names packs and their ids, so a
site's answer is judged by `MapRepoOptions::accept_pack`. A pack added to a running window is mounted
last and wins over the player's own, and a pack kept in the kept folder mounts after the install's, so
"beside his own" needs all three: a version's name (`yard-v<id>.pk3`) whenever a pack of that name is
MOUNTED (not only when the file exists where it would be written), `shut_sources` at the mount, and
`gen3_shut` again when a server is joined and left. `packs_unlisted` alone does none of it on a server
that does not check packs.
