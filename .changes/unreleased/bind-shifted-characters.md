---
type: Fixed
title: Binds of shifted characters such as _ are read
---

A config line such as `bind _ sizedown` was refused with "'_' is not a key". A character typed with shift (`_`, `{`, `?`, `!` and the rest) now binds shift and its key, as `+` already did, and `;` in quotes names the semicolon key.
