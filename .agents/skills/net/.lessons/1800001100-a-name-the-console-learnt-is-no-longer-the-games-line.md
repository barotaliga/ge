---
title: A name the console learnt is no longer the game's line
date: 2026-12-03
scope: engine/server/main.cpp
concepts: [created-setting, set, unknown-line, servergame-console, sync-created, rules, server-cfg, watch]
---

A game takes its rules' own words through `ServerGame::console`, which the dedicated server
calls only for a line its console does NOT know. `set fraglimit 30` in a `server.cfg` makes the
name a created cvar, so from then on `fraglimit 50` is the console's own line: the value moved
and the game was never told (it read `ServerConfig::created` once, at create). The server now
offers every created setting whose value moved to the game before the next frame
(`sync_created`), gated on `ServerCfg::sets` so a quiet frame scans nothing.

Two traps when touching this:

- The registry has ONE watch, and `load_server_cfg` holds it. It fires before the value is
  stored and for the same value again, so act on a count of it later, never inside it.
- The sample game had no rule of its own and no `console`, so nothing in the core's tests could
  see this road. It has `goal` now (in its status line when set, moving no walker, so no digest
  or broadcast changes); reach for it to hold anything about settings reaching a running game.
  `gesample --offline --realtime --for=3 --status=0.5 --root=<dir> --commands=<file>` with a line
  appended to the file mid-run shows it end to end in the status lines.
