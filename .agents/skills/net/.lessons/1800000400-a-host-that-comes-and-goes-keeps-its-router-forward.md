---
title: A window's match comes and goes, so its router forward is kept per frame, with a grace
date: 2026-11-29
scope: engine/server/router.cpp
concepts: [sv-open-port, router, port-forward, listen-server, router-keep, grace]
---

The dedicated server asks the router once at start and tears the forward down at exit, but a
window's hosted match closes and reopens its socket on every map change, on a new `sv_port` and when
hosting stops. Opening the forward where the socket opens would ask the router again on each map.
Instead, the window tells `RouterKeep` which port it wants forwarded each frame (0 means none). The
keeper asks for that port, takes the old forward down before asking for a new port, and only treats
0 as "stop" after two seconds, so a change of map keeps the forward. The keeper's clock is the
caller's, so a test jumps it past the grace instead of sleeping. The keeper also lives outside
`Listen`, because `listen_stop` resets the whole struct.
