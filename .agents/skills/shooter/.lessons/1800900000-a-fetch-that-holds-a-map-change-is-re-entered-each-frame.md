---
title: A fetch that holds a map change is re-entered each frame, and the mod's own asks are dropped meanwhile
date: 2026-12-04
scope: genres/shooter/map_repo.cpp
concepts: [map-repository, map-change, sv-map-repo, pending-map, settings-order, line-cap]
---

A server's change to a map it lacks waits on the repository's fetch (`map_repo_hold`). The change
point runs every frame, so the waiting map is kept in the host (`MapRepoHost::map`) and taken up
first on the next frame; what the mod asks meanwhile (its intermission asks for the next level
again and again) is cleared, or the fetch would be restarted or overtaken. Whether the change ends
the match is kept beside it, since the frame that finishes the fetch no longer knows.

Two things cost a build each: the setting is read by `endpoint_settings`, which runs last when a
game is made, so the repositories are read after it and not where the folder is opened; and a
file at the line cap takes its new glue in a sibling file with plain arguments (the game's state
struct is private to its file), which also keeps the glue callable from a test.
