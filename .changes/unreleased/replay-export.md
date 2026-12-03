---
type: Added
title: replay export cuts a replay file into a game's own demos
---

`replay export <file>` in a game's CLI writes a replay file (.ged) or a demo series (.geds) as single-view demos in the game's own format: one a level a player, or one player's with `--player`. `--list` names the files first. A game offers it by listing its demo writers (`replay::DemoFormat`) in its CLI's spec.
