---
title: A ping read off a handshake is a span once the client asked twice
scope: engine/server/join_ping.cpp
concepts: [ping-limit, handshake, challenge, retransmit, sv-join-maxping]
date: 2026-12-23
---

A client whose challenge answer was lost asks again, and the connect that comes may answer either.
Timing from the first answer reads seconds and refuses a near player; timing from the last can read a
few milliseconds for a far one. `PingSpan` keeps both ends and a limit refuses only when both are out.
QuakeWorld's `sv_minping` and `sv_maxping` are other settings, so the newcomer's limits are `sv_join_*`.
