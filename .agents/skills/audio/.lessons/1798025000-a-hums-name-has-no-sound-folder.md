---
title: A hum is named under the sound folder; a wrong name is silence, not an error
date: 2026-12-23
scope: games/shooters_edge/client/sound/drawn_sounds.hpp, games/shooters_edge/client/demos/demo_sound.cpp
concepts: [hum, drawn-sounds, sound-folder, silent, missing-recording, begun-count]
---

`DrawnHum::name` is `world/fire.wav`, never `sound/world/fire.wav`: the full path finds no recording and
the hum is silent, with every test of what was told still green. When a game's sounds move onto the
box, play one scene through `DemoSounds` with its own packs the old way and the new, and compare the
loudness of each quarter second and `stats().hums`.
