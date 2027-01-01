---
title: An extra word in a stock handshake packet may mean something to a community server
date: 2027-01-01
scope: games/shooters_edge/net/gen3_host.hpp, kits/gen3/client_end_impl.hpp
concepts: [getchallenge, native-protocol, offer, community-server, game-mismatch, silent-server]
---

The original server ignores what follows `getchallenge`; ioquake3's reads the second argument as the
client's game name and refuses a mismatch, so `getchallenge native 8` shut us out of most public
servers while every test against our own and the original server passed. The ask is one word. Check a
handshake change against both programs: `apt-get install ioquake3-server`, then
`/usr/lib/ioquake3/ioq3ded +set dedicated 1 +set fs_basepath <folder holding baseq3> +set sv_pure 1`
with every `sv_master` empty. And show whatever a server prints before the connection is up.
