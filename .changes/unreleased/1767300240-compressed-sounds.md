---
type: Added
title: OGG and MP3 beside WAV and FLAC, for music, sounds and films
---

The engine reads WAV, FLAC, OGG (Vorbis) and MP3 as one thing, whatever the file's ending says. Music plays from the compressed file as it goes instead of being unpacked whole first, and loops without a gap, also where its loop tags say. A film's voices, sounds and music may be any of the four, and `movie_pack` keeps a WAV as a FLAC of the same sound, so a film is smaller to pass on. 24-bit WAV files play too.
