---
title: The pack proof goes out once nothing is left to fetch, and no move goes before it
date: 2027-01-01
scope: kits/gen3/client_end.hpp, games/shooters_edge/net/gen3_remote_fetch.hpp, games/shooters_edge/net/gen3_remote.hpp
concepts: [pure-server, proof, download, original-server, game-state]
---

A third-generation server judges the proof the moment it comes, and the first move of a client it has
not judged puts that client out. Our own server hid a proof sent too early (its packs held no newer
programs), so it passed every test and failed on real servers. An owner that may fetch sets
`ClientConfig::prove_later` and calls `client_prove` where its fetching ends. The program a server
wants is in the newest pack it mounts (pak8 with the last update): a player without it cannot be let
in, only told. Check a join change against the original server on loopback
(`+set dedicated 1 +set sv_pure 1`, every `sv_master` empty), with and without `fs_game`.
