---
type: Fixed
title: Live matches play on a hub served over https
---
A live match never showed on a hub with a certificate: its page tried to open the broadcast's own port, which a browser refuses there. The hub now carries the match itself, so it plays, and whoever runs the hub opens one port only. Joining a game from the page works the same way in a browser that needs the slower path.
