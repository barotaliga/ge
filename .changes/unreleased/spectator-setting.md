---
type: Fixed
title: "`spectator 1` works before joining a server"
---

Typing `spectator 1` before `connect` said the command was unknown, so only `set spectator 1`
joined to watch. `spectator` is now a setting of its own, and a word other than 1 or 0 is sent
to the server as its spectators' password.
