---
type: Added
title: A game's dedicated server hosted in another program
---

`ge::server::HostedRun` runs a game's dedicated server inside another program, such as a game's window hosting its own local match: it opens from the same flags and commands as the dedicated binary, runs the frames due by the host's clock, takes console lines, hands every printed line to the host and closes as the dedicated server ends. `server_main` runs the same settings and frames, so both are one path.
