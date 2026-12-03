---
type: Changed
title: A quiet link costs keepalives, not a packet every flush
---

`engine/net` no longer answers every packet at once with a packet of its own. An ack rides the next packet that goes (a snapshot, an input, a keepalive); only a packet that carried a reliable message is acked at the next flush, and any other ack waits at most `ChannelConfig::ack_delay_us` (100 ms). Two idle ends used to trade a packet every flush for ever, each acking the other's ack: at a 4 ms pump a client of a 20 Hz server received about 5 kB/s of headers. A packet now tells how long its newest ack was held (two or three bytes, when it waited a millisecond or more) and the round trip leaves that out, so `LinkStats::rtt_ms` reads the link and no longer the other end's flush interval. The payload gained that optional hold between its header and its messages, so builds before and after this one should not be mixed. The new `net-quiet` lab holds a link's cost flat across pump intervals.
