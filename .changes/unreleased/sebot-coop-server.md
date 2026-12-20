---
type: Removed
title: The dedicated coop server's own companions
---

`sv_coop_bots` is gone from the dedicated server (`sesv` with `sv_coop 1`). The server runs the campaign on its own until someone joins. To bring companions, start them with `sebot connect <server> --coop=escort`. The `sv_coop_bots` setting in the game's own window stays, and starts that many sebot companions.
