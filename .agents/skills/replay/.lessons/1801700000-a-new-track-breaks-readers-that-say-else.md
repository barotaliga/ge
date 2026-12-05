---
title: A new track in a server's stream breaks every reader that says "keyframe, else frame"; take chunks by their track
date: 2026-12-04
scope: engine/server/record.cpp, engine/replay/commands.hpp, tests/server_record_test.cpp, engine/lab/labs/tv_lab.cpp, engine/lab/labs/server_record_lab.cpp
concepts: [track, commands-track, player-input, reader, unknown-track, server-record, tv-commands, shared-frame]
---

The server's stream had two tracks for a year, and four readers (two tests, two labs) fed every
chunk that was not a keyframe to the game's frame reader. The commands track (players' input) made
a third, and each of them would have read commands as frames. A reader names the tracks it takes
and passes by the rest; `playback_open` already did. Grep for the track constants before adding
one, and list the track in the header only when the stream really holds it, so a game that has
not learnt the track yet never sees it.

What a game hands the recorder a frame (its frame bytes, its commands) is asked once a frame and
kept on the `Server`, never once a recording: `--record`, the TV and a match's own file run side
by side, and a game may hand a frame's worth out only once.

A delta against "the command before" must start over where a block ends, on both sides, or a seek
and a late viewer read garbage; the test that proves it reads the last block alone with a fresh
state.
