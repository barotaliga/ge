---
title: Several dedicated servers in one process take turns on one lock, so no game code needs guarding; their per-process globals become thread_local
date: 2026-12-09
scope: engine/server/main.cpp, engine/server/config.cpp
concepts: [ports, many-servers, one-process, host-lock, thread-local, port-cfg, servers-folder, hitch]
---

`--ports` runs `serve_one` per port on its own thread, and every server holds the host's mutex
from its frame's start to its next wait (`host_sleep_until` lets it go around the sleep). The
game modules keep a few function-local caches (the baseline progs in `qw_bot_team.cpp`, the
localized text in `classic/content/files.cpp`) that are not thread-safe; taking turns makes them
safe without touching them. Anything `run` keeps per process (the console log, the packet log,
the log prefix) is `thread_local`; the terminal's editor is the host's, handed on when its server
ends. One server loading a map holds the lock, so its neighbours print a hitch warning at start in
a debug build (600-1400 ms on Quake II and Quake III maps with ASan): expected, not a fault. A
test that passes `+set net_port N` as ONE argument (a `+command` with its words) must be read
word by word: `port_of` splits every element of the command line.
