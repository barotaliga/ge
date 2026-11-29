---
type: Added
title: NEW GAME sets the bots, the lobby, the name and the password
---

MULTIPLAYER ▸ NEW GAME now has BOTS (how many sit beside you when the match opens), LOBBY (warm up on the map until everyone is ready), HOST NAME and PASSWORD rows, for a match in the window and for the dedicated server it can start alike. The window's server takes `sv_bots` and `sv_password` like the dedicated one, and `secli host` hands the window `--name`, `--password` and `--bots` too; the password is never shown on the screen, kept in a cfg file or printed back.
