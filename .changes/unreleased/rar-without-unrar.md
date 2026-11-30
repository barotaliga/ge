---
type: Changed
title: RAR archives read through libarchive's readers
---

RAR 4 and RAR 5 archives (plain or solid) are read straight from memory through libarchive's BSD-licensed RAR readers instead of unRAR, so every game on the engine, GPL ones included, can open downloaded `.rar` recordings; no temporary file is written. Encrypted archives and later volumes of a set are refused as before.
