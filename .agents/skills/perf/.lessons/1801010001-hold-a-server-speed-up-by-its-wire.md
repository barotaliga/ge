---
title: Hold a server's speed-up by the hash of every datagram it sent
date: 2026-12-23
scope: bot/squad/tick_meter.hpp
concepts: [server-tick, wire-hash, datagrams, bots, sebot-q2-duel, sebot-q3-versus, slots, percentiles]
---

`labs sebot-q2-duel --wire=1 --slots=16` (and `sebot-q3-versus --wire=1`) hashes every datagram of the
match and prints the tick's mean, median and p99. Bots react to what they are sent, so one changed bit
changes the whole match and the hash: the same hash is the proof that the speed-up changed nothing.
Time it alone on the machine: beside a build the p99 read ten times too high.
