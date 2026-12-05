---
title: Read a demo's input from its commands track when it opens, a client recording's own later
date: 2026-12-05
scope: games/shooters_edge/client/demo_keys.cpp, games/shooters_edge/client/demo.cpp
concepts: [demo-keys, commands-track, open-demo, keys-overlay, demo-clock]
---

The keys over a demo come from two places: a replay file's commands track, read in `open_demo`
before the file is unpacked (the packed bytes are gone afterwards), and a plain client recording's
own commands, which `demo_commands` reads by opening the recording again. The second must never
run inside `open_demo` (it would open itself forever), so the window reads it the first time
`demo_keys` is on. The track's times and the window's demo clock (`DemoState::time`) are the same
clock on a Quake III Arena server's recording and on a client recording (the `se-inputs` lab
measures it), so the keys need no offset. Show only the buttons someone holds in the recording: a
game's header can name a dozen (Quake III Arena's gestures and orders) that would bury the keys.
