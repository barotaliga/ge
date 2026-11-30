---
type: Added
title: The server's owner changes a stock server's settings from the menu
---

On a QuakeWorld or Quake II server without a match mod, OPTIONS ▸ SERVER SETTINGS now lets a player who holds the server's remote console password (`rcon_password`) turn the map, the deathmatch rules, the limits and the name; each change goes over the remote console and the page shows the new value. Without the password those rows stay dimmed. `rcon` sends a QuakeWorld server a time-stamped hash of the password (`cl_crypt_rcon`, on by default), which stock servers require; the window no longer crashes when a join is given up while its map is still loading.
