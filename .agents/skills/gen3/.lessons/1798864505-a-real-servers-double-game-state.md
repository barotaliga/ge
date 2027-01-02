---
title: A real server may send its game state twice, and a pack asked for twice stops for good
date: 2027-01-02
scope: games/shooters_edge/net/gen3_remote_fetch.hpp
concepts: [server-packs, fetch, game-state, real-servers, mod-packs]
---

A loopback server sends one game state, so a second `download` never showed there. To see it, build
a scratch copy of a server that sends the state twice, over a link of a few milliseconds: the
server takes the `nextdl` words before it opens the file anew, then waits for them again. A player's
run with `cl_shownet 2` names it at once ("a game state" twice). And for a drop after a fetch, let
an OLD mod pack be the last one in: a fetch whose last pack is a recent one hides a wrong order.
