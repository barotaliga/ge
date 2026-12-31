---
title: Join the rules and the server end in a played match before trusting either half
date: 2026-12-03
scope: games/shooters_edge/games/q3/net/q3_serve.hpp, games/shooters_edge/games/q3/net/q3_serve_trial.cpp
concepts: [serve, rules, server-end, slot-order, reconnect, respawn, fire-button, quiet-tail, map-restart]
---

Three things only showed once clients played a match through the server end. A client's slot
is the order its connect landed in, not the order the trial started it, so compare a client with
the rules' player by address or name. A connect that replaces a client reaches the rules at
once (their refusal is the answer) while the old client's drop is still queued as an event:
tell the rules the old one left first and swallow that one queued drop. And a scripted player
that holds fire from its spawn never fires, since the game waits for the button to come up
after a spawn; a chart that goes flat after a restart is that, not a broken restart. End a trial
on a lossy link with two quiet seconds before comparing what clients hold with what the server
holds, or what is still on its way reads as a fault.
