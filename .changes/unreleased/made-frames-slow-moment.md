---
type: Fixed
title: "A slow moment no longer switches frame generation on"
---

`loop::MadeFrames` asks for five slow seconds in a row before it makes frames, and looks at the
game's own rate again five seconds after a start. A turn into a new part of the map had switched it
on for 40 seconds in a game that draws at the display's refresh.
