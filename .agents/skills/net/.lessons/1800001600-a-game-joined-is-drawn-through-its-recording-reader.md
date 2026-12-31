---
title: Draw a joined game through the reader that plays its recordings, fed by the client end's own recorder
date: 2026-12-03
scope: games/shooters_edge/games/q3/net/q3_remote.cpp
concepts: [remote, join, recording-reader, growing-recording, client-end, hands, move-packets, lab-step]
---

A game module's remote side needs two things from its client end: the hands turned into the
game's moves, and a state the window can draw. Where the game's recording is the server's
messages as they came, the second is free: start the end's recorder before the join, append its
blocks to the window's drawn recording each step, loop the reader until it runs dry, and clear
its `ended` mark (the end of the bytes is only as far as the server has sent). Erase what was
read before appending, or the file grows for the whole match.

Two things cost a round here:

- **The drawn view is the hands' angles plus the server's turn for the player**, set every step
  from the newest snapshot. Reading the view out of the snapshot draws it a snapshot late.
- **A lab that steps the window once a server frame measures nothing about pace.** Step the
  remote several times between server frames (and advance the simulated network with it), and
  measure speed against the game's clock over several snapshots: a client sends its moves in
  packets of a few, so the server runs five in most frames and ten in some, and a
  snapshot-by-snapshot speed reads as spikes that are not a fault.

- **The first guess after a spawn is corrected once, and that is the game's.** The first state
  a server sends carries no gravity until it has run a move, so a player who spawns above the
  floor is guessed standing and then falls. Let a lab allow that one correction and list each
  correction with its time, so a second one is seen at once.
