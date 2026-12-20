---
type: Fixed
title: A player or bot who joins mid-match wears their own figure at once
---

In a joined match (Quake III's single player and skirmish on the window's own server included), a bot added with `addbot` mid-match, or a player who joined after you, was drawn in a stand-in's figure until you died or the level ended. The world is now read again behind the one on screen as soon as a newcomer's figure is missing, so they wear their own figure within the moment the read takes, as the original game loads a newcomer's figure at once when it plays on the same machine. A timedemo still waits, so its timing is not upset.
