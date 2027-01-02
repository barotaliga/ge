---
type: Added
title: Songs as notes, played on an FM sound card
---

`MusicPlayer` plays MIDI files and their short form (MUS) with a game's own bank of FM instruments, through a two-operator FM chip with 9 or 18 voices. Notes come out as loud, as high and as many as the sound library of the time had them, measured on it; those rules are a part a game can replace. A song goes round without a gap. New in `engine/audio`: `song.hpp`, `fm.hpp`, `fm_bank.hpp`, `fm_driver.hpp` and `fm_song.hpp`, and the `music-fm` lab.
