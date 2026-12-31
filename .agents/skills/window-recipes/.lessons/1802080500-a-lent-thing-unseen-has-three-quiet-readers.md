---
title: Another game's thing that does its work unseen has three quiet readers
date: 2026-12-26
scope: games/shooters_edge/games/q3/client/
concepts: [q3, classic-remix, missing-model, props, effect-models, cable]
---

Quake II's hook pulled the player in Quake III Arena while neither it nor its cable was drawn, and
every test passed. Three places, each quiet: a numbered model is read by `q3_read_any_thing` (its
`q3_read_thing` takes only `.md3`); an effect without a `kind` is dropped by the shared loop; and at
quality 0 the effects' own models are drawn by `Q3WornEffects`, which reads only what a worn set
asks for. A picture from the window (`sleep 3` twenty times after `devmap`, never one long sleep)
finds all three in a minute.
