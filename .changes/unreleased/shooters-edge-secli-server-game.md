---
type: Fixed
title: The player command line's server commands follow the game you play
---

`secli host --dedicated`, `server set` and `settings set` use the game being played, Quake II and Quake III Arena included. Before, they always started and set up Quake's server, and `settings` did not read a game's own config.
