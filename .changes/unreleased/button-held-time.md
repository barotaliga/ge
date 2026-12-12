---
type: Added
title: A console button keeps when it went down and how long it was held
---

`Console::key` takes the input event's own time (`at_ns`), and each `Button` keeps `down_at_ns` and
the time held since the game last asked (`take_held_ns`, `take_held_ms`), so a tap shorter than a
frame keeps its true length.
