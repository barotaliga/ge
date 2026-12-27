---
type: Added
title: A recordings library leaves out another game's files
---

Where games share an ending or a folder, a `RecordingReader` answers false with `ReadState::elsewhere` for another game's file: the library remembers it and shows it in no list, search or count (`RecordingLibrary`).
