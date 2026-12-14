---
type: Added
title: A classic game's own config over your config for every game (cfg_save_game)
---
`cfg_save_game` saves what you changed as the loaded game's own config (`config.<game>.cfg` in its
settings folder), read after your config for every game so it wins in that game alone, and kept up
to date by the game's own saves while it exists; `cfg_save_game <name>` and `cfg_load_game <name>`
keep named configs for one game, written only when you ask. `cfg_reset_game` deletes the game's own
config and brings back your config for every game. In Shooter's Edge `cfg_save` writes your config
for every game, `cfg_save <name>` a named config beside it that `cfg_load <name>` reads, and
`cfg_reset` deletes your config for every game (`cfg_reset all` each game's own too).
`f_demostart`, `f_demoend`, `f_demomatchstart`, `f_focusgained` and `f_sbrefreshdone` now run
whatever `tp_triggers` says, which gates only what fires inside a match.
