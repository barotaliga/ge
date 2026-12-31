---
title: A server that says goodbye on its socket must be freed before the socket
date: 2026-11-30
scope: games/shooters_edge/client/listen/listen.hpp
concepts: [sv-master, master-beat, listen-server, destruction-order, use-after-free]
---

`Server::~Server` closes the server, and a server that beat to masters (`sv_master`) sends its
goodbye on its socket as it closes. The window's `Listen` declared its socket after the server, so
when a `Listen` was destroyed whole (the window closing, or a test's `Listen` going out of scope)
the socket was freed first. The goodbye then wrote to freed memory, which ASan caught as soon as a
test hosted a match with `sv_master` set. `close_match` had always freed them in the right order,
which is why nothing showed until then. Declare a socket before anything that sends on it in its
destructor, because members are destroyed in reverse order.
