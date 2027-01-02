---
title: An old sound library is measured by its commands to the chip, not by its sound
date: 2027-01-02
scope: engine/audio/fm_driver.*, engine/audio/fm_song.*, tests/golden/audio_fm_card.txt
concepts: [fm, driver, recording, original, comparison]
---

To play a game's songs as it did, run it in an emulator that records the chip's commands, with songs
of your own in the place of one of its songs: a sweep of strength and volume, a bend, more notes
than voices. The registers give the rules exactly; a recording of the sound only says "close". Begin
such a song with seconds of silence, or the recording misses its first notes. Then compare its real
songs the same way, moment by moment: one wrong order among voices let go at once moves every later
note, and only a long song shows it. The made-up songs and their commands are kept as the golden;
the game's own never are. An emulator's sound file may run a hair fast: take the rate from the lag.
