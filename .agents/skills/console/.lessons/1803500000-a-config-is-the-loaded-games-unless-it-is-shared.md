---
title: Every config is the loaded game's, but the series' and the defaults
date: 2026-12-30
scope: games/shooters_edge/client/content/install_configs.cpp
concepts: [per-game, own-config, autoexec, exec, series-config, per-game-flag]
---

A setting flagged `kPerGame` read by its plain name goes to the loaded game only while
`Cvars::set_reading_own_config(true)`; otherwise it lands on the shared value, which the game's own
one hides. Wrapping only the game's saved files in it left `autoexec.cfg` and a player's `exec`ed file
with no effect once the game had a value of its own. So the switch is off for the series' configs and
the defaults, and on for everything else, until the next game loads.
