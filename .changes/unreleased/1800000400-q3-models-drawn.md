---
type: Added
title: Quake III Arena's player figures read, joined and drawn
---

A Quake III Arena player figure is read whole from the game's files: its legs, torso and head with the coarser models the game shows from afar, the skin files that give each surface its material, and the animation table that runs legs and torso on their own clocks. The parts are joined at their tags, turned behind the view as the game turns them, lit from the map's light grid and drawn through the same materials as the map. The `q3-look` lab's `--figure` stands a figure on a map with the gun it holds and, given the game's own third-person frame from the same eye, scores the view: all 29 figures of the game hold 99.96% or more of their pixels within 4 levels of the game's frame. The game itself does not draw figures yet.
