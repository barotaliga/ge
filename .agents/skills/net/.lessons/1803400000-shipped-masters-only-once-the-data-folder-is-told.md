---
title: A game program asks the shipped masters only once it has told its data folder
date: 2026-12-28
scope: games/shooters_edge/net/shared_masters.hpp
concepts: [masters, shared-servers, data-folder, labs, private-match]
---

`net::set_shared_data(root)` is said by a program's `main` alone (the window, `sesv`, `sehub`, the TV
and forward hops). A lab or a test that opens the same browser or server says nothing, so no folder is
read and no real master on the internet is asked. A new program has to say it or it lists no server.
A hosted match nobody else can join clears `ServerConfig::masters`: `shared` is its default now, and a
private match would otherwise be reported to every master marked `announce 1`.
