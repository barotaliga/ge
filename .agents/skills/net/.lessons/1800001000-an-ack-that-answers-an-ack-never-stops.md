---
title: An ack that answers an ack never stops, and a delayed ack must tell its hold
date: 2026-12-02
scope: engine/net/connection.cpp
concepts: [ack, delayed-ack, ack-only, keepalive, ping-pong, idle, hold, rtt, resend-timeout, pump]
---

Marking every received packet as owing a packet back at the next flush makes two quiet ends
trade one packet a pump for ever: the answer has a sequence of its own, so it is answered too.
The `net-quiet` lab showed 5 kB/s of headers at a 4 ms pump under a game's traffic. Three things
had to change together:

- Only a packet that carried a reliable message is acked at the next flush; any other ack waits
  for a packet to ride (`ack_delay_us`, or `kAckEvery` packets).
- An ack that waited would read as round trip (a ping 25 ms over on a 20 Hz server), so a packet
  tells how long its newest ack was held and the sample leaves it out.
- The resend timeout must NOT leave it out: it reads reliable packets' samples whole, since it
  has to outlast the other end's turnaround. And `connection_audit` waits the ack delay longer
  before it calls a packet lost.

A scripted test that models the wire's delay as "the other end answers 40 ms later" reads as a
40 ms hold now; give the script a real wire time (`pump(..., wire_us)`).

Checking a net change before the tree has built: the old `libge_net.a` with the changed objects
replaced (`ar r`), linked with `engine/lab/main.cpp` and one lab, runs that lab in a minute.
