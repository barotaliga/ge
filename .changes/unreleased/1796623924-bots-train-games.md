---
type: Added
title: secli bots train --games and --skip-games choose recordings by the server's game folder
---

`secli bots train --games=<a,b>` keeps only recordings whose server ran one of those game folders, and `--skip-games=<a,b>` leaves those out, so capture the flag, team fortress, rocket arena and bots' recordings (which also have teams or two players) stay out of a deathmatch net. The store keeps each recording's game folder.
