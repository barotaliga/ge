---
title: A broadcast of recordings is a clock every viewer shares, not a stream
date: 2026-12-04
scope: engine/tv/playlist.hpp, games/shooters_edge/client/tv_program.cpp
concepts: [tv, playlist, broadcast, shared-clock, live, seek, share-link, web-viewer]
---

A TV node that plays a list of recordings round and round to everyone at once.

What cost a round here:

- **Send where the broadcast stands, not its blocks.** The node says which entry is on the air
  and how far in; a viewer fetches that file by its hash and plays it as any demo, seeking to the
  moment. Every format the game plays works at once, and stepping off (next, previous, any entry,
  a time) is the player's ordinary seek. Lay the round on the wall clock (`playlist_epoch`), so
  two nodes with one list stand at the same place too.
- **Live is a rule with two slacks.** A viewer is live when he is on the entry on the air and
  within a few seconds of it; when his entry ENDS the slack must be shorter, or a viewer a little
  behind is carried along as if live and one who stepped off is too. Test the end of an entry for
  a live viewer and for one who stepped off, each on its own.
- **A test that pauses a viewer must end before the entry does**, or the broadcast moves on and
  the check compares two different recordings.
- **The viewer's page code is compiled only by the web preset.** A change to
  `games/shooters_edge/web/viewer.cpp` passes precheck uncompiled: build it
  (`cmake --preset web`, the `shooters_edge_viewer` target) before the push. Keep what can be
  tested out of it (`client/tv_program.cpp` is built and tested natively).
- **`make lab` builds every test's executable** and can fill a cloud session's disk: build the
  `labs` target alone (`cmake --build build/debug --target labs`) and run `build/debug/labs`.
