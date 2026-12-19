---
title: A pack's id is proved right by the original client's own pack list, and a download crawls unless loading clients are paced by rate
date: 2026-12-03
scope: kits/gen3/packs.cpp, games/shooters_edge/q3/net/q3_packs.cpp, games/shooters_edge/q3/net/q3_net_server.cpp
concepts: [pure-server, pack-id, pure-proof, pack-download, send-window, loading-client, interop-script]
---

No unit test can say a pack id is the one the game's clients compute: a client that is told ids
it cannot match mounts nothing and stops. The check is the original client joined to our pure
server (`bash /mnt/project-files/q3-interop/pure.sh <out> <root>`): its log lists each of its
packs as on the pure list or not, and one pack it lacks arrives in its home folder byte for
byte.

A client that is loading gets an empty snapshot a second. A pack's blocks ride those snapshots,
so a download ran at one block a second until a slot with a pack going was paced by its rate
like a client in the game. Any new stream that rides the snapshots of clients not yet in needs
the same look at that second.

A pure server draws its level's feed from the server end's own stream of random numbers, and
only when it is pure: drawing it always would have moved every challenge after it and every
lab digest with them.
