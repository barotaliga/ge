---
type: Fixed
title: secli bots train --width and --depth start a net of that size
---

When the store's last net is of another size, `secli bots train --width=<n> --depth=<n>` now trains a net of the asked size from nothing and says so; before, it went on from the last net and its size, dropping the flags without a word.
