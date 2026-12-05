---
type: Added
title: A dedicated server's seats change at the next map
---

`sv_maxclients` set on a running dedicated server now becomes its number of seats when the next map loads, instead of waiting for a restart. The server prints the new count, or why it stays (a player still sits in a seat past it).
