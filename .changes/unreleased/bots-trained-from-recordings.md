---
type: Added
title: Bots can be taught from people's recordings
---

The `se-botml` lab reads client recordings into training rows (what a player could see of his place in the map, what his hands did), `genres/shooterbots/train/botml_train.py` trains a small net from them, and the lab holds the net against people's picks and puts it at the controls along their paths. The net runs in C++ and gives the same result on every platform.
