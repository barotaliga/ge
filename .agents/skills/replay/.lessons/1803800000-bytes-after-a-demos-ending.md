---
title: Bytes added to a classic demo are safe only after its normal ending
date: 2026-12-30
scope: games/shooters_edge/client/demos/demo_metadata.cpp, games/shooters_edge/classic/recorded_start.cpp
concepts: [demo, dem, qwd, mvd, dm2, dm68, trailer, disconnect, end-marker, metadata]
---

Tried in the original games: a description after the closing message (`.dem`, `.qwd`) or the end marker
(`.dm2`, `.dm_66`) plays with the same number of frames. The same bytes in a demo without its ending
stop Quake with an error, Quake II with an error line and QuakeWorld with "Corrupted demo", so add the
ending first. A `.mvd` takes it in a record addressed to nobody BEFORE its last one: its players read on
past the closing message. Community players also walk a `.qwd` by record to find its length, so what
follows its end is shaped as a record.
