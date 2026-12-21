---
title: A second game on the served match writes its rules over its own state and a bare host
date: 2026-12-21
scope: games/shooters_edge/rtcw/net/rtcw_serve.hpp
concepts: [serve, served-match, rules-calls, host, pick-rules, unseen, crtp, template-per-release]
---

Return to Castle Wolfenstein went onto `gen3/serve.hpp` with no rules module of the kind Quake III
Arena has: it wrote its rules as free functions over its own `RtcwGame` (level start, connect,
begin, move, typed, frame) and a host of a dozen lines (the server end on a `Transport`, every
datagram read in `pump_in`), and the served type is a class template per release whose calls are
each one line onto the rules (most inline in the header). Instantiate the base for each release at
the END of the file that holds the calls, after the derived template's members. A game whose pick
rule depends on the game type can still use the static `kPick` when the release fixes it (the
campaign's server takes only the player on this machine, so its `unseen` is constant). What the
base cannot yet do for it: mark the unseen entities in a snapshot's copy (the view copies states
with no game call). Test it with a pipe transport (`open_pipe_transport`) at loopback addresses,
since a single player server answers only this machine.
