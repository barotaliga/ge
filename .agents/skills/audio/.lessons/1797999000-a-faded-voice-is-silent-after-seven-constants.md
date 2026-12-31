---
title: A stopped sample is silent only 7.5 fade constants later; a drawn sound goes through drawn_sounds
date: 2026-12-23
scope: games/shooters_edge/client/sound/drawn_sounds.hpp, engine/audio/synth.hpp, tests/shooters_edge_drawn_sounds_test.cpp
concepts: [sample-stop, fade, hum, drawn-sounds, test-silence, voice-budget]
---

`sample_stop`'s fade is a time constant, not a length: 0.04 s is silent, and the voice free, after
0.3 s. Add the 0.1 s a hum is held untold and a test must render more than 0.4 s before it asks for
silence. The 32 sample voices are all shared out in `demo_sound.cpp` (effects, loops, beds, hums): a
new kind of sound takes its voices from one of those, or it steals from a game's own.
