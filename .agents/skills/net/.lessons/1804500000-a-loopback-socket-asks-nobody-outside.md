---
title: A socket bound to loopback asks nobody outside, and the container does not show it
date: 2027-01-01
scope: engine/hub, engine/tv, engine/server
concepts: [hub-ip, loopback, bind, asking-from, masters, strace, einval, private-hub]
---

A program told to listen on 127.0.0.1 must still ask from every address: Linux answers a send to another
machine with EINVAL and macOS drops it, and the log blames the network. A test that sends to this
machine's own address passes either way. Check the bind itself: `/proc/net/udp` while it runs, or
`strace -f -e trace=bind,sendto` with a peer in 192.0.2.0/24.
