---
type: Added
title: Quake III Arena's wire and recordings are read
---

The game's protocol 68 is in the tree from its bits up: the bit stream and its prefix code, entities, the player's state and commands as deltas, game states, snapshots and server commands, the channel with long messages in pieces. A `.dm_68` recording reads whole into its snapshots (the `se-q3-demo` lab); the window does not play one yet.
