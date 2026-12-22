---
type: Fixed
title: cfg_reset_game leaves your other games alone
---

When a game has its own config (`cfg_save_game`), `cfg_reset_game` now resets that game only. Before, the settings and keys your other games share were reset with it.
