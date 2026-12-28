---
type: Added
title: Shooter's Edge keeps its data where you say, with fs_data and fs_data_game
---

`fs_data "<folder>"` sets the folder for Shooter's Edge's settings and every game's files, and `fs_data_game "<folder>"` the folder of the game you play alone, which may be the folder it is already installed in. Type `cfg_save` and the game asks whether to move what you have: yes moves it, no leaves it where it is, unused. Nothing in the new folder is written over, and nothing leaves the old one until its copy is checked and in use. The choice is found by the game, `secli`, the dedicated server and the hub, and a folder on a drive that is not connected is said and never replaced (M119l).
