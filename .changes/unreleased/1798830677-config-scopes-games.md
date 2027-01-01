---
type: Added
title: One config for all the games, with lines for one game alone
---

Between `scope qw {` and `}` in any config, a player's or a server's, the lines are for that game only: its own settings, keys and aliases. `q1`, `qw`, `q2` and `q3` are the names, and the games' folders too. Without braces, `scope q2` counts to the next `scope` or the end of the file.
