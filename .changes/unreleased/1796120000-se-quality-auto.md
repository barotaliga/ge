---
type: Added
title: Shooter's Edge's r_quality auto
---

`r_quality auto` picks Shooter's Edge's picture level for you as you play: it reads the GPU's busy time on each frame (not its wait for a free drawable) and, while the frames take longer than `r_budget` (8.3 milliseconds by default, 120 frames a second), steps one level down at a time, never back up to a level that was too slow; with plenty of room it steps up, no higher than the shipped level 9. Resizing the window starts it over; typing a level or changing a picture setting by hand ends it. `r_quality` alone says when auto is on.
