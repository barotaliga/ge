---
type: Fixed
title: "The engine builds on Windows again"
---

Reading RAR archives stopped the Windows build: a system header's `min` and `max` macros broke the reader's own use of those words. They are now kept out of that file.
