---
type: Fixed
title: A demo's first frames no longer show the level from outside it
---

When a demo or a level loaded (the title's demos at the game's start included), the first frames came before the recording sent its player, and the window drew the world from the map's origin, outside the level. The demo readers now say when a frame has placed the eye, and the window draws no world until one has (at most 3 s, for a recording that never places it).
