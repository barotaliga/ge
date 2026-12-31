---
title: Pair a client recording to a multiview by its snapshots, the rest by the nearest place
date: 2026-12-07
scope: games/shooters_edge/client/demos/mvd_keys.cpp
concepts: [mvd, multiview, keys-model, pairing, client-recording, every-player, spectator-recording]
---

Reading every player off a multiview recording sets `Demo::every_player`: the reader otherwise
reads only the records meant for the tracked slot (a record to some players carries a mask), so a
pass over every player could miss what was sent only to others. Clear `present` before each
`next_frame` to know whom a frame updated (it is never cleared by the multiview reader). Real
multiview recordings come at 20 to 30 frames a second (half the files at about 21), so a stretch
between a player's frames holds about four of his commands. A client recording's frames and a
multiview's sit on the same server clock to within tens of milliseconds, but only about a quarter
of them are of the same snapshot (the same place to the 1/8 unit): pair those exactly, and for the
rest take his frame NEAREST IN PLACE within 40 ms (not the last one before it): the true commands
then land within 1 unit of the next frame on 33% of stretches against 23%, and the view's error
falls from 0.9 to 0.5 degrees. 20 of 484 client recordings in the training folder were a
spectator's (`recorder_watches`): their commands moved a watcher, so they are refused as truth.
Five old multiview files open with a banner record before the server data and are not read as
multiview at all (`is_multiview`).
