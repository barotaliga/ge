---
title: Work on a finished recording goes to a worker with the file's bytes, since the frame is short and the file may join a series
date: 2026-12-04
scope: games/shooters_edge/client/demos/hot_append.cpp, engine/server/main.cpp
concepts: [autorecord, worker-thread, hotspots, frame-time]
---

`ServerGame::recorded` runs inside the server's frame, and reading a 20 minute 4on4 through
(`demo_hotspots`) took about 0.22 s in a release build, many frames. A hook that does real work
reads the file's bytes at once and hands them to a worker thread: right after the hook returns,
`series_keep` may fold the loose file into a `.geds` and remove it, so a worker given only the
path can find nothing. One worker takes jobs in order (two matches of one map never write its file
at once) and is joined at exit with its last job done; a test waits on it (`hot_wait`).
