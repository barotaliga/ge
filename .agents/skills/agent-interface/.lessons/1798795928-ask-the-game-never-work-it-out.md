---
title: What a setting ends up as is asked of the game, never worked out in the CLI
date: 2027-01-01
scope: engine/cli/game/config_ask.cpp, engine/console/report.hpp
concepts: [settings, config, trace, report, secli, player-config]
---

A game's start has its own order, layers and late changes, so a CLI that reads the configs itself is wrong
sooner or later. `ask_game` starts the window by `Spec::report_words` and reads its `cfg_report`. A new question
about values is a new reading of that `Report`, not a second loader; what a report lacks goes into `make_report`.
`load_player` is for names, ranges and which file a line goes to. Every write goes through `write_config`, which
keeps the backup and asks whether the game runs.
