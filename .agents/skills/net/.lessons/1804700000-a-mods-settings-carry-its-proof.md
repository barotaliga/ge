---
title: A mod's own settings are part of the player's info; a server may check them seconds after the join
date: 2027-01-02
scope: games/shooters_edge/games/q3
concepts: [userinfo, mod, cgame, osp, black-box, loopback]
---

"Missing OSP client cgame" while the mod's program ran: it registers a setting with the
"told to servers" flag (2), and the flag was dropped on the way through the host. To see it, run the
original server program with the mod and its check on (`+set fs_game osp +set server_ospauth 1`) and
read the player's info by rcon (`dumpuser <name>`). The check comes two
seconds after the player enters, and the window loads the level in the background for longer than
that: it therefore enters only once the level is drawn (`Remote::enters_loaded`, `drawn_level`). A
fix that arrives too late looks like no fix: time the server's log against the window's first.
