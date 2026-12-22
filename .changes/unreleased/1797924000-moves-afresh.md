---
type: Fixed
title: A client moves at once on a level whose clock went back
---

A level started again in place with an earlier clock, as a loaded save does, no longer refuses a client's moves until its clock has caught up: a new game state starts the moves afresh at both ends of `kits/gen3`'s connection.
