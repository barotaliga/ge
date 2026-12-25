---
type: Fixed
title: nQuake's settings are named as its own, and go when it is turned off
---

In Quake the console now says which of a setting's values is nQuake's default. Settings files written before nQuake became a set of defaults kept its values as if the player had chosen them, so they stayed after `cfg_nquake 0`; those lines are taken away while it is off. A value the player chose stays.
