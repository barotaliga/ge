---
type: Fixed
title: A key tap shorter than a frame keeps its length
---

The console's key edges now carry each key event's own time instead of the time the frame handled it, so a `+` bind held for less than a frame reads its true length. `ui::console_time` gives the same for a game's other buttons.
