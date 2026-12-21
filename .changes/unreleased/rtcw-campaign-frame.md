---
type: Added
title: Return to Castle Wolfenstein's campaign runs its level scripts each frame
---

A campaign level now sets up every scripted entity's and character's script when it starts, sends the scripted entities their spawn events, and runs them each frame over the game's state: moves to markers, triggers between entities, characters and the player, objectives met and missions failed.
