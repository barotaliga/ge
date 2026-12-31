---
title: A game's servers reach the browser by four functions and one line of its module row
date: 2026-12-03
scope: games/shooters_edge/games/q3/net/q3_list.cpp, games/shooters_edge/games/q3/net/q3_module.cpp, engine/net/server_list.hpp
concepts: [server-browser, server-query, master-list, module-row, sim-network, ping-column]
---

The browser (menu/servers_page) and the engine's server list know no game: a game hands them a
`ServerQuery` (a status ask and its reader, a master ask and its reader) through its module
row's `browse`, with its LAN ports and its master's port. Nothing else is written, so a test of
the four functions against the game's own server on a simulated port, with a ten-line master
in the test, covers the whole path.

A master's list of addresses in six raw bytes can hold any byte, the list's own end word
included: tell an address from the end by the stride (the separator seven bytes on), never by
looking for the word.

A lab's simulated network made with no conditions answers in the same instant, and the page
then draws a ping of 0 as a dash: give the network the `lan` preset so the column has numbers.
Under `wifi` the lab's one scripted player was not in the game eight seconds on; the picture
uses `lan`, and that slow join is not looked into yet.
