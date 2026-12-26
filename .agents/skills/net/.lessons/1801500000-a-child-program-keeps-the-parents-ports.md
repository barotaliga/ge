---
title: A program started by a server holds the server's ports after it is gone, unless every socket is opened close-on-exec; and nothing ends it when the server is killed unless something outside the server does
date: 2026-12-26
scope: engine/net/os_socket.hpp, engine/server/keeper.cpp, engine/hub/relays.cpp
concepts: [sockets, cloexec, inherit, port-taken, orphan, child-process, hub, relay, keeper]
---

A hub that was closed could not be started again: a TV node it had started still ran, and held not its
own ports only but the hub's too, inherited at the fork. `ss -ltnup` names the holder. New sockets pass
`keep_from_children`; a program that starts others hands their ids to a `Keeper`, whose watcher ends
them once the pipe to its parent closes, however the parent went.
In a test an ended orphan's process id stays "alive" until the container's first process collects it,
which some never do: have the child write what it saw to a file and read that.
