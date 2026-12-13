---
type: Added
title: The system pointer can be hidden over a game's window while it stays free
---

`ge::platform::set_pointer_shown(window, shown)` hides or shows the system's pointer over the window
without relative mode, for a menu that draws its own arrow; `pointer_shown(window)` reads it.
