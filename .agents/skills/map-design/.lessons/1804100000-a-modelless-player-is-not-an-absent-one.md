---
title: A player with no model number is not an absent player; ask player_stands, and give a game a sample
date: 2026-12-25
scope: games/shooters_edge/client/demos/demo_players.hpp
concepts: [live-map, players, demo-entity, present, modelless, sample-recording, followed-player]
---

The live map showed no players in the third generation's games for as long as they were in: it
asked `players[slot].model > 0`, and those games never name one (nor send the followed player as an
entity). Nothing failed, for the labs drew the older games. Shared code that asks who is there calls
`player_stands`. A shared view is held over every row of `client_modules()` by a test that plays each
module's `sample_recording`, so the next game fails until it shows. To film a match: `sesv --offline
--for=60 +set bot_minplayers 8 --record=x.ged` plays a minute in seconds and holds every player, where
a client's recording holds only whom he could see.
