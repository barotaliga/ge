---
type: Added
title: Links from the hub say which game the server plays
---

`join`, `spectate` and `tv` links carry `?game=<id>` when the hub knows the game; a game's player CLI reads it as `Ctx::link_game`.
