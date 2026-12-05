---
title: Tap a player's commands where the shared loop runs them, and start the list over where each frame starts
date: 2026-12-04
scope: genres/shooter/client.cpp, games/shooters_edge/server/rules_runner.hpp, games/shooters_edge/server/commands_ran.hpp, games/shooters_edge/q3/net/q3_serve.cpp
concepts: [commands-track, tv-commands, player-input, ran, rules-runner, hand-over, demo-inputs]
---

Quake, QuakeWorld, Quake II and Quake III Arena all take `sh::Packet`s through the rules' runner,
but each runner runs a packet's commands its own way (the shared loop's lost-packet repeats and
speed check, Quake II's time budget, a hosted game library's think). Keep the command where each
runner hands it on (`sv.ran`), not where the packet arrives, or the track holds commands the
game never ran. Quake III Arena's dedicated server skips the runner: its one door is the serve's
own `arrived`.

A list a recorder reads once a frame must be started over by the frame's owner (the runner's
`frame`, the shared loop's `server_frame`, the serve's frame), never by its reader: a paused
frame runs no loop, and a lab or test that never records must not grow it. The test that proves
it counts the commands of a recorded match against frames times players.
