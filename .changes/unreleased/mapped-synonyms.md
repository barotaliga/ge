---
type: Added
title: A game's spelling of a setting may write its own values
---

A setting a classic game writes with other values is now one setting too: the game's spelling maps each of its values onto ours, and setting it prints both, for example `cl_nopred 1 (cl_predict: 0)`. QuakeWorld's `cl_nopred` and Quake II's `cl_gibs` now set `cl_predict` and `cl_gibfilter`, so a player's choice holds in every game.
