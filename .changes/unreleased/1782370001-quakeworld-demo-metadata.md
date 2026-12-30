---
type: Added
title: What a QuakeWorld recording holds, as JSON
---

`secli replay metadata <demo>` reads a `.mvd` or `.qwd` into the demo metadata standard: the day, the
map, the players with when they came and left, each match with its scores and teams, and every player's
statistics, taken from the file when the server left them there and worked out from the frag messages
when not. `secli replay index` does it for a folder.
