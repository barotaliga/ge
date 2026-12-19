---
type: Fixed
title: Quake III starts in its menu at the size the window had
---

ESCAPE on Quake III Arena's first menu page does nothing while nothing is loaded, so the page no
longer drops away for a frame. A classic game's saved video mode (`r_mode`) no longer resizes the
window at every start; the window keeps the size it had, and only a change you make resizes it.
The Quake III client built alone (`make quake3`) starts again.
