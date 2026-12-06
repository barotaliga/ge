---
type: Changed
title: The bots' trainer streams its rows, so a store of any size trains in one run
---

The bots' trainer (`genres/shooterbots/train/botml_train.py`, run by `secli bots train`) reads its rows a pool at a time instead of all at once: memory stays near 3 GB however many recordings the store holds, and unpacking on four threads beside the training makes it faster (100 recordings: 88 s, was 151 s) with the same agreement. `--pool` sets the rows read together, `--held-most` the held-out rows scored each epoch.
