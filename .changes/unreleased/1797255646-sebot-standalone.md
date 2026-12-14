---
type: Changed
title: sebot, the standalone bots, joins a server as a client
---

The bots' command line is now `sebot` (it was `sebots`), built on its own with `make sebot` from the new `bot/` tree: `sebot connect <host:port> --count 4` joins a QuakeWorld server with a squad of bots. A flag's value may follow it after a space. The squad builds its map's routes from what a client is sent when it joins, with no game rules run beside it, and reads its flags from a `bot.cfg` (`--config`, else `./bot.cfg`, else `<basedir>/id1/bot.cfg`), the command line winning over it.
