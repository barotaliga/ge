---
title: When every client of a live trial hears nothing, look for the last trial's server and for a shared qport first
date: 2026-12-27
scope: games/shooters_edge/labs/gen3_interop.hpp, games/shooters_edge/games/q3/labs
concepts: [interop, live-trial, qport, port-in-use, bad-line]
---

A script played on two live servers over a bad line got no answer at all, and the line looked at
fault. It was not. Two causes give the same silence: the servers of the trial before were still
holding the ports (`timeout 50` outlives the clients), so the new ones never listened; and labs run
at the same time against one server with the same `--seed` have the same qport on the same address,
which the server takes for one player joining again. Stop the servers by their pids when the clients
are done, and give clients that run at once their own `--seed`. `strace -e trace=network` on the lab
tells the two from a real fault in a few seconds.
