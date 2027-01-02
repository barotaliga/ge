---
title: An instrument bank's octave is read off its bass and proven by a chord
date: 2027-01-02
scope: engine/audio/fm_bank.*, engine/audio/fm_song.*
concepts: [fm, bank, pitch, octave]
---

The public descriptions of the `#OPL_II#` bank give each voice a note offset and do not say from
where it counts. Most melodic voices have -12 with a multiple of 1, which would put a bass at 20 Hz,
so the files count from an octave below. To prove a pitch without ears, list the notes the song
holds at a moment and the strongest peaks of the render's spectrum there: they agree to a tenth of
a half step or the table is wrong.
