---
title: A client dropped while loading runs no command until a snapshot marked as in the game reaches it
date: 2026-12-23
scope: kits/gen3/server_end_impl.hpp, kits/gen3/client_end_impl.hpp
concepts: [drop, snapshot, pure-server, words, original]
---

- Our client end runs commands at once, so only the original's client shows this fault, or a test
  that reads the snapshot's flag.
- To see what the original's client told the player: run it hidden, `agent_sleep 900 "exec x.cfg"`,
  and have the cfg print `com_errorMessage`, take `agent_capture` and `agent_quit`. The console's
  line of the drop is a broadcast and proves less than the error page.
- A server that checks is tried with three folders of our client: the game's packs, those and one
  more, and those with one changed.
