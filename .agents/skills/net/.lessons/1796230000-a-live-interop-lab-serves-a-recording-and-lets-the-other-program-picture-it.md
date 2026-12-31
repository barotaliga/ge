---
title: Prove an end against a live program both ways, and let a recording stand in for the game
date: 2026-12-02
scope: games/shooters_edge/games/q3/labs/se_q3_interop_lab.cpp
concepts: [interop, live-server, live-client, udp, recording, follow, flood-protection, rate, not-run, tap]
---

Two ends that hold a session with each other, and read the other program's measured bytes, still
have to meet the program running. Quake III Arena's did, in both directions, with no game of ours
behind either end:

- **Our client end on its server** needs only a script: a move every 13 ms on the server's clock
  as the last snapshot told it, a numbered line every two seconds. The proof is what the server
  did with them: the player's origin drawing circles of one size, each line coming back as chat.
- **Its client on our server end** needs a level and something to see. A recording gives both:
  its game state is the level, and its snapshots, sent on the recording's clock with the
  "following" move flag set, are a match the client shows as it would a followed player. The
  client's own screenshot tool then pictures our server end's work.
- **A tap on the client end** (every server message unmasked, before it is read) makes any
  session a recording; the other program playing it back is a third proof for free. Start
  keeping at the first game state.
- **Read a missing command as the other program's rule first.** The client's line said at entry
  never reached the game: flood protection takes one command a second and its own first words
  had just gone. The original drops it the same way.
- **Mind the defaults a LAN hides.** The classic client asks for 3000 bytes a second, which the
  original ignores on a LAN and our end does not yet: a handful of snapshots a second looks like
  a broken delta chain and is only the rate.
- The smoke run reports "not run" with the commands, so CI stays deterministic.
