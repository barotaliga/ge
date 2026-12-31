---
title: More loops in reach than voices: sum those of one recording before the playback
date: 2026-12-23
scope: games/shooters_edge/client/demos/demo_sound.cpp, games/shooters_edge/games/rtcw/client/rtcw_loops_heard.cpp
concepts: [loop, voices, merged-loops, loop-attenuation, fall-off, reach, pan]
---

The playback has ten loop voices, and a level may hold dozens of fires in earshot. A game whose loops
carry far sums them by recording itself: one `DemoEntity` each on slots past the snapshot's, the summed
loudness in `loop_volume` and `loop_attenuation = 0`. Add the directions up weighted by loudness and put
what is missing of a unit vector overhead: the side then stays right however the listener turns. A game's
own fall-off law fits in the same place, with no change to the shared channels.
