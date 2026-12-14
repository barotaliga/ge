---
type: Changed
title: Configs save only what you changed; cfg_reset deletes config.cfg; f_start and f_exit hooks
---
`cfg_save` and every automatic save now write only the binds, aliases and settings you changed from
the defaults, so a later change to a default reaches every setting you never touched. `cfg_reset`
puts everything back and deletes `config.cfg` (`cfg_reset all` also deletes each game's own config);
run `cfg_save` afterwards to write one again. `cfg_save`, `cfg_load` and `exec` take a config name
with or without `.cfg`; a named config is written and read only when you ask. The alias `f_start`
runs once at startup after every config (`alias f_start "cfg_load empezar"`) and `f_exit` when the
game quits. `con_synonyms` picks whether other clients' and games' names for settings and commands
work (0 off, 1 on and saved as typed, 2 on but hidden and saved by the game's own names).
