---
type: Added
title: Bots learn where the places their team names are
---

A teammate's line that names a place ("lost RA", "mega safe", "going to ra", "enemy at RL") now reaches the trained bot as that place on the map, where it lies from the bot, and what was said of it: held by us, lost, enemy there, help needed or a mate coming. Team lines saying "in 1 minute" are read as 60 seconds, and "rl[low]" as the place "rl low". Training reads a map's place-name file (`se-botml --locs=<folder>`, else the game's `locs/<map>.loc`), so rooms like "water" or "tele" are found too.
