---
type: Added
title: Recordings keep what every player pressed
---

A replay file (`.ged`, and so a series `.geds`) can hold every player's input on a new `commands` track: the buttons held, the view's angles and the move, command by command, as the server ran them. The server core's recorder writes it for any game that hands its commands over (`ServerGame::tv_commands`); `sv_demo_inputs 0` leaves it out. `<game>_cli replay inputs <file>` lists each player's commands and, with `--out`, writes every one as a line of tab-separated text.
