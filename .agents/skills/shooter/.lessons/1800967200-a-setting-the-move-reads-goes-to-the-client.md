---
title: A server setting the shared move reads must reach the client's prediction, and a test needs a slow link to show it
date: 2026-12-05
scope: games/shooters_edge/q3/net, games/shooters_edge/q3/server
concepts: [prediction, system-info, sv-wear, worn-clock, dedicated-server, sim-network, test-harness]
---

Quake III Arena's move runs on both ends, so anything the server feeds it (a fixed step, the
worn weapons' clocks) must be told in the system info and set on the window's `Q3Predict`, or the
window guesses by other numbers and the server's answer corrects it. Keep the setting in the
rules' shared settings (`bind_rules`, read in `q3_read_item_settings`) so the dedicated server
has it too: a setting added only beside the listen server's own (`add_settings`) never reaches
the dedicated one.

On the simulated network with no latency the window runs one or two moves ahead, too few for a
wrong clock to show; give the link a delay (`LinkConditions::latency_ms`) and check the test
fails with the fix taken out.
