---
title: A long closing word is stepped over by its length, and costs every reader that takes the whole end
date: 2026-12-31
scope: engine/replay/closing_words.cpp, engine/replay/metadata_own.cpp, engine/replay/series.cpp
concepts: [closing-word, trailer, pictures, reading-the-end, geds, reclose]
---

A list of thousands of recordings reads each one's end. A word of 100 KB among the closing ones (pictures)
makes that end longer than the 64 KiB read at first, so `own_of_file` goes from word to word with
`closing_word` and reads only the one it wants. A new long word: leave it out of a `.geds` entry's copy
(`ged_meta`), keep `metadata` last (`set_pictures`), and write through `reclose`, which leaves the rest byte
for byte.
