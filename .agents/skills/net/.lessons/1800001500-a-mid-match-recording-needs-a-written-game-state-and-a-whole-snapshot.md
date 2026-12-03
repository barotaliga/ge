---
title: A recording started mid-match needs a game state of the client's own writing, then a whole snapshot it asks for
date: 2026-12-03
scope: games/shooters_edge/q3/net/q3_net_client.cpp
concepts: [recording, dm-68, mid-match, game-state, whole-snapshot, delta, client-end, interop-script]
---

A client's recording is the server's messages as they came, and every snapshot after the first
is a delta from a message the reader must already hold. Started mid-match, the file has none of
them, so two things open it: a game state written from what the client holds NOW (the config
strings as server commands have changed them, with the command sequence already reached, so the
file's later commands follow on and none is run twice), and then silence until a snapshot that is
a delta from nothing. The client gets that one by asking: its next moves say "no delta" until it
comes, and deltas resume after. Checked by counting: a few snapshots lost to the wait, a handful
of whole ones asked of the server, zero unusable in the file.

Whether the file is right is settled by the game's own program playing it
(`bash /mnt/project-files/q3-interop/record.sh <its checkout> <out>`): a timedemo that reports one
frame fewer than the file's snapshots played it whole. Its picture must be taken mid-play, not by
the timedemo run, which ends in under a second and pictures the menu.
