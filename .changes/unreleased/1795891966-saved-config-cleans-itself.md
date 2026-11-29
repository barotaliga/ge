---
type: Changed
title: A saved config drops the settings no game has
---

`cfg_save` now writes each setting the game archives by its name alone (`r_bloom "0.5"`), and keeps `seta` only for a player's own variables and for settings a `seta` archived. When a setting is renamed or taken away, its line in a saved config is reported once, with the nearest name suggested, and the next save is without it. A config saved by an earlier version has its `seta` lines of such names left out as it is read, in one line that names them.
