---
title: A server's own recording ends in the middle of its broadcast; id 69 is the E of EndOfDemo
date: 2026-12-30
scope: games/shooters_edge/games/q1/net/qw_mv_state.cpp, games/shooters_edge/games/q1/net/qw_watch.cpp, games/shooters_edge/games/q1/net/qw_watch_tv.cpp
concepts: [relay, multiview, broadcast, disconnect, end-of-demo, late-viewer, map-check, watcher]
---

"unknown message id N" at a low byte is often text read as a message: print N as a character first.
On a live QuakeWorld broadcast a disconnect only ends the server's own file (after each match), and
the same level goes on: the end is the closed connection. Fixtures that stop at the disconnect hide
this, so test with one in the middle.
A spectator is asked for the map's checksum like a player. Proving "no map at hand" needs an empty
`HOME` and `XDG_DATA_HOME`, or the machine's own install answers.
