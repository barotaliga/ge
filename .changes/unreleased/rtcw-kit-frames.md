---
type: Changed
title: Return to Castle Wolfenstein's deltas use the shared entity and player frames
---

Return to Castle Wolfenstein's entity and player deltas now run on the third generation's shared
frames, with only the game's field tables and list sections of its own. A multiplayer count past
the table is cut to it, as the original game's reader does. Recordings made with the original game
still read and write again to the same bytes.
