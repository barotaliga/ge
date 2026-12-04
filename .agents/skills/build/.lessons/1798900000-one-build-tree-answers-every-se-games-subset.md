---
title: One build tree answers every SE_GAMES subset; reconfigure it instead of making a tree per subset
date: 2026-12-04
scope: games/shooters_edge/CMakeLists.txt, .github/workflows/ci.yml
concepts: [se-games, game-module, single-game-build, reconfigure, ccache, labs, digest]
---

To prove a game module links alone, configure one release tree with `-DSE_GAMES=<id>` and build
the five binaries by name (`shooters_edge shooters_edge_dedicated shooters_edge_setv
shooters_edge_bots_cli shooters_edge_hub_bin`). The first subset costs a whole release build
(about 12 minutes warm); the next one is a reconfigure of the SAME tree with another `SE_GAMES`
and rebuilds only Shooter's Edge's libraries (about 3 minutes). The configure log's line
`Shooter's Edge without the game modules: ...` and `BUILD-LICENCE.txt` say what the tree holds.

The `labs` target builds in such a tree too, and a module's lab run there at its smoke flags
prints the digest `tests/digests/<lab>.txt` keeps: the cheap proof that a subset changes nothing.
Stop the session's background `make build` first: two builds at once take over half an hour each.
