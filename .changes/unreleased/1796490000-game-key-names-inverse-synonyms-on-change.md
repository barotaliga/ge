---
type: Added
title: A game's own key names, settings that run the other way, and settings that move others
---

A game can name keys in its own spellings while it is loaded (`set_game_key_names`), name a setting that is one over ours (`add_inverse_synonym`: a brightness where higher is brighter read as our `gamma`), and run code after a setting changes (`Cvars::on_change`: a video mode's number writing the window's size).
