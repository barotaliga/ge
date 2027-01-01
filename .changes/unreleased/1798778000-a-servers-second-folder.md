---
type: Added
title: A server can keep what it writes in a folder apart from the game's
---

`--keep=<dir>` on a dedicated server puts its recordings, accounts, keys, logs and history in that folder instead of beside the game, and reads the `server.cfg` and `servers/<port>.cfg` there after the game's own, so they win. A game's command line gets the same from `Places::keep`: `server set` writes there, `server settings` reads both, and `host` passes it on. A server with `sv_demo_master` makes its `server.key` and `demo-outbox` in the game's folder again, not in the folder it was started from.
