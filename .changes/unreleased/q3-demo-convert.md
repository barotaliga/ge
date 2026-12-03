---
type: Added
title: Quake III Arena recordings converted to and from the replay file
---

`secli demos convert <name>.dm_68 <name>.ged` makes a Quake III Arena recording a replay file that plays, seeks and broadcasts like a server's own, and `secli demos convert <match>.ged <name>.dm_68 --pov=<player>` writes one player's eye of a recorded match as a recording the game's own program plays. A round trip keeps every snapshot's player state and entities (the `se-q3-demo` lab).
