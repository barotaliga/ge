---
type: Added
title: Separate volumes for effects, music and ambience
---

`s_volume_effects`, `s_volume_ambience` and `s_volume_music` (the same setting as `bgmvolume`) set the loudness of a game's sound effects, its places' ambient loops and its music, each on its own synth bus (`engine/audio/faders.hpp`). `volume` stays the master over the effects and the ambience; the music has its own fader, as in the classic games.
