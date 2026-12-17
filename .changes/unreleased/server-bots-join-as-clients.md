---
type: Removed
title: The server no longer seats bots for players
---

A player's bots now join a server as clients through the game's bot program, so the engine's server drops what seated them itself: the `sv_bots` setting (on a dedicated server and in a hosting window), the dedicated server's `--bots` flag, the lobby's `addbot` and `removebot` words, `ge server --bots` and the player CLI's `host --bots`. The server's own bot seats stay for labs and tests, set in code.
