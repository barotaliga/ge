---
title: A new form of download is named only to our own client; the server keeps serving every other client the old way out of the same files
date: 2026-12-04
scope: games/shooters_edge/games/q1/net/qw_server.cpp, games/shooters_edge/games/q2/net/q2_net_server.cpp, games/shooters_edge/net/ge_ext.hpp
concepts: [map-pack, mappack, download, stock-client, ge-ext, serverinfo, stufftext, precache]
---

A map played out of its pack changed nothing for a client that knows nothing of packs, because
the servers' `read_file` already goes through the search path's `find_file`: the map and each
sound come out of the pack one by one. The pack itself is an extra, named where only our client
looks: QuakeWorld's server info takes a key any client ignores (`*mappack`); Quake II sends no
server info to clients, so the name is a stuffed line before `precache`, and a stuffed line a
stock client does not know is run as a console command, so it is sent only to a client that
agreed a bit of the ge set. The client checks the name is the pack of the map it is joining
and falls back to the files one by one when the pack does not come: the offer can never cost a
join. Both clients fetch the map before its sounds, which is what lets a keeper start a pack at
the map's own file.
