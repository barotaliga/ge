---
type: Added
title: "`loop::MadeFrames` decides when frame generation pays, from the rates shown"
---

The engine's own rule for a window with frame generation: made frames only where the shown rate
rises by a quarter over the game's own, with the display's refresh as the bound. It reads the rate
alone past the slow frames after a change, checks what was shown and backs off where that falls
short. It gives the window its log line, and `always` forces made frames for tests.
