---
title: Cvars::set_watch is one slot and misses half the sets; follow a value through the trace
date: 2026-12-27
scope: engine/console/cvar.cpp, engine/console/cvar_layers.cpp, engine/console/trace.cpp, engine/server/config.cpp
concepts: [set-watch, cfg-trace, provenance, scope, held-saved, traced]
---

A server's settings layers hold `Cvars::set_watch`, so nothing else may take it. It is also not
called for a refused set, a common value under a game's own (`Cvars::set` returns early), another
game's own value, a setting `set` creates, or a saved value held until its setting is registered.
Each of those paths tells `Cvars::traced` instead. Which set is in force cannot be stored when it
is made: loading a game, a lock, a macro setting or a restart changes it later with no set, so
`in_force` works it out from the setting as it stands and compares the value.
