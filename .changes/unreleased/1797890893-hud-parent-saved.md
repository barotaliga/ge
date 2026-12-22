---
type: Fixed
title: a HUD element hung from another keeps its place
---

An element you moved onto another with `hud_element <id> parent` lost its offsets the next time the game started. They are now kept, and an element taken off its parent goes back to its corner instead of leaving the screen.
