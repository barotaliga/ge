---
type: Fixed
title: A running server takes its settings at once
---

Setting `sv_password`, `sv_hostname`, `rcon_password`, `sv_timeout` or any other core setting that is not latched on a running dedicated server now changes the server's status, its listing, its remote console and its recordings from the next frame; before, the console showed the new value and the server kept the old one until a restart. A game that keeps its own copy hears of the change through `ServerGame::configured`, and may name its own `sv_timeout` default (`ServerGame::default_timeout_s`).
