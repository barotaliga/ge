---
title: Tests of .qwz pack their own recordings against an invented Qizmo; a real one is never in the tree
date: 2027-01-01
scope: games/shooters_edge/games/q1/net/qwz.hpp, games/shooters_edge/games/q1/net/qizmo_files.hpp
concepts: [qwz, qizmo, packed-demo, test-encoder, is-qwz]
---

The table and words a `.qwz` is packed with are the player's, so `shooters_edge_q1_qwz_test` writes a table, a
program and a recording of its own. `is_qwz` leans on the real table: a packet kept as it came is so rare
that the first bytes are `80 00` to `80 08`. An invented table must keep that symbol rare (row 242, symbol
0), or nothing packed with it is taken for a `.qwz`. To check real ones, put Qizmo's two files in `qizmo`
beside `id1` and compare `secli replay metadata` with the server's `.mvd` of the same match.
