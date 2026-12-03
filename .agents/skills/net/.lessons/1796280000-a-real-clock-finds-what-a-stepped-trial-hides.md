---
title: Run a server on a real clock with a foreign client before calling its timing right
date: 2026-12-03
scope: games/shooters_edge/q3/net/q3_serve.cpp, games/shooters_edge/q3/net/q3_net_server.cpp
concepts: [real-clock, residual, microseconds, snapshot-due, frame-jitter, ping, first-ack, lag-meter, extrapolation]
---

A trial stepped in exact 5 ms hid three timing faults that a 1 ms sleep loop on a real socket
showed at once. Time passed added as whole milliseconds loses the fraction of every pass (12%
of the clock at 1.5 ms a pass): keep the residual in microseconds. "Due when the wall clock
reaches its time" skips a whole frame whenever the frame lands a millisecond early: schedule
what goes out with frames against the frame nearest its time (half a frame of slack). And a
value stamped by every packet that names a snapshot holds the last stamp, not the first: guard
it so the first wins. The other program's own instruments are the quickest test: the original
client's lag meter drew constant extrapolation, and the scoreboard a 50 ms ping on loopback.
Add a test that drives the frame with uneven passes (1.3 and 1.9 ms) and counts clock, snapshots
and ping.
