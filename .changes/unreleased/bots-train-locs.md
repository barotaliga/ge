---
type: Added
title: Bot training reads maps' place-name files
---

`secli bots train --locs=<folder,folder>` reads each map's `.loc` file (else the install's own `locs/`), so the places teammates name in team lines ("water", "tele", "bridge") are found on the map when bots are trained. The team-line reader no longer takes a score in brackets, chatter like "you take" or a player's tag for a place, and reads "666" as the pentagram and "100h" as the mega.
