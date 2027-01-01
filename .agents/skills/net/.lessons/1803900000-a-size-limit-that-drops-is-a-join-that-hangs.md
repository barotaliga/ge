---
title: A hop with a size limit of its own holds players at joining, and only some of them
date: 2027-01-01
scope: engine/hops, engine/net
concepts: [proxy, signon, join, stuck, size-limit, silent-drop, largest-datagram]
---

The proxies' link dropped datagrams over 1440 bytes without a count or a word. Play went on, since a
game's packets in play are small; a join is a run of the largest packets a game has (up to 1458
bytes), each repeated until it is answered, so one over the limit never got through. Whether a player
met one hung on how the packets filled, so three of six stuck and it looked like a race.
When a join hangs through a hop and not without it, print the sizes the hop refuses first. A hop
takes `net::kMaxDatagram` whole, splitting what its own header pushes past it, and its trial sends
every size from the largest down.
