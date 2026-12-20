---
type: Added
title: Return to Castle Wolfenstein's level scripts are read and run, and its item table is in
---

The single player campaign's level scripts and cast scripts are read from the player's own packs, with a fault that names the file and line, and run event by event with the actions every scripted thing shares. The single player item table and the weapons' ammunition rows are in the game's own numbering.
Every campaign map's entities are spawned from its own entity text, with the game's key rules, filters and items.
Every entity command in the campaign's scripts is read as the level loads, with the names it reaches found on the map.
Every character the campaign places is set up from its own row, the entity's keys and its cast script.
