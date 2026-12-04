---
title: An inner archive is mounted into a search path of its own first, then moved in
date: 2026-12-04
scope: engine/vfs/search.cpp
concepts: [nested-archive, pak-in-pak, add_archive, map-pack, mount-order, depth]
---

`add_archive` mounts the archives in an archive's top folder over it. Each one is read into a
search path of its own before its sources are moved into the real one, for two reasons: a file
that only looks like an archive (`broken.pak`) must leave no half-mounted source behind, and a
map's pack is told by what it holds (`maps/<its own name>.<ending>`), which is only known once it
is read. A map's pack stays a plain file entry, so the map's lookup finds it by name. The depth
is counted through the recursion (four inner levels), which is also what stops an archive that
holds itself. `add_directory` and `add_file` mount no inner archives: a game folder's top folder is
`add_game`'s.
