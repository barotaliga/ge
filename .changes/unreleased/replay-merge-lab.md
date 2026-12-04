---
type: Fixed
title: Replay merge no longer shares a type's name with the demo player's timeline
---

The merge's reader of a recording and the demo player's timeline bar had a type of one name, which could crash `secli replay merge` on a client recording. A new lab, `se-replay-merge`, exports a bot match as every player's recording and merges them back.
