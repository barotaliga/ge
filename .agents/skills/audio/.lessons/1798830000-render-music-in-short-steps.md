---
title: Music is checked by rendering between frames in steps shorter than the lead
date: 2027-01-01
scope: engine/audio/music.cpp, tests/audio_music_test.cpp
concepts: [music, stream, ring, test, limiter]
---

`MusicPlayer` decodes as it plays. `frame` guarantees only `kMusicLeadFrames` (8192) queued, so a
test or a lab that renders more than that between two calls of `frame` may hear a gap, by the luck
of the reader's thread. Render in steps of 480 with a `frame` before each. Keep a steady test
signal under about 0.25 at the output: above it the limiter leans on a constant level slowly and
an exact comparison fails though nothing is wrong.
