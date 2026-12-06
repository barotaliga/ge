---
type: Fixed
title: Team status binds read whole, ammunition included
---

The bots' team-message reader now reads status binds the way players write them (`0/36/rl:91`, `200r/142/rl:15`, `r111/78rl:0`): armor and its kind, health, the weapon and its ammunition. A launcher's rockets (`rl:91`) were read as armor before. The reader also understands 99% of the team lines of recorded matches (was 62%): deaths with the enemies counted, asks, items up, places alone, timers in seconds or minutes.
