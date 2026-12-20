---
type: Added
title: sebot plays with a trained move net and where head
---

`sebot --net=<file.genet>` and `--where=<file.genet>` (or `net` and `where` in `bot.cfg`) make
every bot move with a trained net and choose its key area with a trained where head; a file that
does not fit is refused with the reason, and the bots play on their own.
