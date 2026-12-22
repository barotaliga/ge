---
type: Fixed
title: a game's own default.cfg no longer overrides or replaces the player's settings
---

A setting put at the engine's default in a game whose `default.cfg` sets another value is saved and kept, and what a game's `default.cfg` set is no longer written to the shared config, where the next game took it. `reset` goes back to the loaded game's default. A program that loads games itself calls `Cvars::begin_defaults()` before the game's own files and `Cvars::keep_defaults()` after them.
