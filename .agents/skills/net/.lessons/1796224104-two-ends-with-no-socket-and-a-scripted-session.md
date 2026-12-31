---
title: Write a game's two ends with no socket, and hold them with a scripted session on the simulated network
date: 2026-12-02
scope: games/shooters_edge/games/q3/net
concepts: [server-end, client-end, trial, simulated-network, burst-loss, snapshot-equal, negative-zero, seed, reconnect, digest]
---

Quake III Arena's server end and client end take datagrams through `receive`, send through a
callback and tell the game what happened as events. A test then sits them at one table and steps
10 ms at a time with no network at all, and `q3_trial` puts the same ends on `engine/net`'s
simulated network under each preset. What that taught:

- **Compare, do not eyeball.** The trial keeps what the server built for every message
  (`Q3SentFrame`) and compares each snapshot a client could use with it, whole structs by
  `memcmp`. The first failure was a negative zero (the wire has one zero): the script adds
  `+ 0.0f` to what it computes, as a rules layer's values must be normal before they are sent.
- **The loss chain is per packet on each directed link.** A link that carries a datagram a second
  (a client waiting for its game state) can stay in the bad state for many seconds: a "stall" of
  8 s on the `bad` preset was a real run of 13 lost datagrams, not a fault in the ends. Count a
  link's loss runs before debugging the protocol.
- **A resend made for a healthy link is the weak spot on a bad one.** Three waits showed up only
  under burst loss: the answer to a connect lost once, the second piece of a long message, a
  game state whose acknowledging message was lost too. Each got its own timer on the server end.
- **Seed 1's first draw can be degenerate.** Mix the seed before handing it to the network, or
  the same client loses its first datagram on every preset.
- **Add a client's connections together.** A counter read at the end sees only the last
  connection of a client that left and came back; bank the counts when the connection ends.
- **Give the worst preset time.** At 10 s the returning client was still loading on `awful`; the
  tests and the lab run 20 s.
