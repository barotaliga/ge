---
type: Fixed
title: Classic remix's settings work on the command line
---
Starting the game with `+cr_enabled 1` (or any other `cr_` setting after a `+`) said "unknown
command", because the remix settings were made only after the command line had run. They are
now made before the configs and the command line, so remix can be turned on at start.
