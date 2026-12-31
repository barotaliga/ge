---
title: A stock QuakeWorld server and the window both run in the container
date: 2026-11-29
scope: .agents/skills/window-recipes/, games/shooters_edge/menu/server_page.cpp, games/shooters_edge/games/q1/net/qw_admin.cpp
concepts: [recipe, stock-server, xvfb, rcon, hashed-rcon, server-settings, use-after-free]
---

The row's last check had waited on a desktop for days because "the window needs a display". It
does not: a stock QuakeWorld server built from its own source in a scratch folder (QuakeWorld's
own game program beside the shareware pack's maps, no match mod) and the debug window under
`xvfb-run` with `SDL_AUDIO_DRIVER=dummy` ran the whole recipe here in minutes. The first runs paid
for themselves twice: the debug build's address checks caught the window freeing a joined
server's folder while its map was still read on a thread, and the server's log ("Bad rcon")
showed a stock server takes only the hashed password, which the window had never sent.
