---
title: Tell a broadcast at the rules' step, and make the core's other passes one byte
date: 2026-12-03
scope: games/shooters_edge/games/q3/net/q3_serve_tv.cpp
concepts: [broadcast, tv-frame, server-record, rules-step, core-pass, player-view, link-timeout, scratch-buffer]
---

A game whose dedicated server passes many times between two steps of its rules (to read the port)
is asked for a `tv_frame` at every pass. The players' states move at each pass as their moves
come in, so a frame per pass records ten times what any client is sent. Write the match when the
rules' clock has moved and one plain byte otherwise; the first cut cost 6,500 bytes a second for
four players standing in a hall, most of it nothing.

What cost a round here:

- **A lab that compares `player_view` with the playback at every pass** then sees differences
  that are not faults: keep the live view at each step and repeat it for the passes between.
- **A plain marker byte is read before the bit reader**, not through it: the game's coding packs
  every byte, so a byte pushed raw does not decode as itself.
- **A megabyte of scratch made new for every frame and every view** was most of the lab's run
  time under the sanitizer. Keep the room between calls and zero what was used.
- **The node under a session has its own silence timeout** (five seconds by default). A game
  whose own patience is minutes must set it on the link's config for host and join, or a client
  that stalls on a level load is dropped with no reason given. A test of it must run past the
  link's timeout after the stall, since the queued datagrams keep the link alive at first.
