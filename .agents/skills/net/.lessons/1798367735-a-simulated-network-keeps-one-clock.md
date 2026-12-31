---
title: A page opened again on the simulated network must go on with its clock
date: 2026-12-27
scope: engine/lab/labs/server_browser_lab.cpp
concepts: [server-browser, simulated, clock, timeout, server-index, lab]
---

The server browser lab opens the page, closes it and opens a new one hours later. The new page's
clock began at 0 while the simulated network's stood far ahead, so every answer came "late": each
kept server was asked three times (4,000 packets for 1,400 servers) and read a ping of thousands.
Call `frame(<the network's seconds>)` on the new page before `open`; a test that does the same in
`tests/serverlist_known_test.cpp` needs it too. When a count of packets is a small multiple of what
you expect, look at the clock before the policy.
