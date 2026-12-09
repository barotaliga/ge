---
type: Added
title: Many servers from one dedicated server process
---

Every game's dedicated server takes `--ports=27500,27501` (or a range, `27500-27503`) and hosts a server on each port from one command and one process, each with its own console, sockets and match. Each port reads its own `servers/<port>.cfg` (the base game folder's, then each mod's) after `server.cfg`, so whatever it sets wins for that port only; this file is read for a single server's port too. Every printed line starts with its port, `@PORT` picks the server typed lines go to, `@PORT LINE` runs a line on one and `@all LINE` on every one, and `--explain` explains each port's values.
