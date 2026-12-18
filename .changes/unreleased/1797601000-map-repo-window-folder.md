---
type: Fixed
title: A map fetched from our own QuakeWorld server is played, and servers print their map fetches
---

Joining our own QuakeWorld server, the window kept what the server sent in a folder named after the server's game folder, which no install holds, so a map it lacked was fetched but never loaded. Such files are now kept in, and read from, the game being played. The QuakeWorld and Quake II servers also print their map repositories' fetch lines on their own console, not only to the players.
