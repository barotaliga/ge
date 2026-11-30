---
title: A sealed server lists itself only once its join key is ready
date: 2026-11-30
scope: engine/server/server.cpp
concepts: [hosting, sealed-node, join-key, listing, rendezvous]
---

A server whose native node is sealed opens that node only when its join key is ready (the master
answers the host-key ask some frames after `server_open`). Hosting needs the node, so a listing
started at open time found none and the match was never listed. The server keeps where to list
(`Server::list_at`, `list_visibility`) and retries `try_listing` every frame until it is listed,
taking the host id and the master's tag from the key at that moment so the advert carries them.
Held by `tests/shooters_edge_qw_login_test.cpp`
`classic_login_a_sealed_match_behind_a_router_is_reached_with_the_accounts_token`.
