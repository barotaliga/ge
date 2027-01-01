---
title: A join can begin before the window's files are open, and a file written during one is not on the search path
date: 2027-01-01
scope: games/shooters_edge/net/window_words.cpp, games/shooters_edge/net/gen3_remote.hpp, games/shooters_edge/classic/content/map_versions.cpp
concepts: [connect-at-launch, packs_from, wire_remote_files, add_file, map-version, real-window]
---

A join test that opens its files first and keeps its files in a map passed while the window failed
twice: `+connect` starts the join before `wire_remote_files` runs (so read `Remote::packs_from` when a
level is told, never when the join starts), and a search path lists its folders when opened (so a
file kept during a join needs `vfs::add_file`). Before closing a join row, run it once in the real
window: `window-recipes`' run.sh under `xvfb-run` against a local `sesv`, with a trial folder of
linked packs (`fs_data_<id>=<folder>`).
