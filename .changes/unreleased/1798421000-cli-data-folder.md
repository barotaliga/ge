---
type: Added
title: A game tells its CLI where the player's data folder is
---

`gamecli::Spec::data_folder` names the folder whose `servers/` the CLI's `masters` and `servers` commands read, so a master added there is seen by the game and its other programs when their data folder is somewhere else. `--shared-servers` still wins.
