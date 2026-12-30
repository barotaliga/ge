---
type: Added
title: A game's CLI shows settings kept in files of their own
---

A game that keeps some settings in a small file read before its config names it in `gamecli::Places::first`: `settings list` and `settings get` then show its values, and `settings set` still writes to the config, which wins.
