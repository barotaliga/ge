---
type: Added
title: cfg_save_auto, where a program saves your settings on its own
---

The engine's console can hold `cfg_save_auto`: 0 saves only when you type `cfg_save`, 1 (the default) saves the config in force when you quit or change game, 2 saves each game's settings to that game's own config. A game registers it with `add_auto_save` and asks `auto_save` before each save of its own; the choice is kept for every game, even at 0.
