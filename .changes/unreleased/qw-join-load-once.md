---
type: Fixed
title: Joining a QuakeWorld server loads the level once
---
Joining a QuakeWorld server used to load the level twice when the server sent its model list in more than one piece, which happens on most maps. Light and skins were read twice, so joining took longer than it should. The window now waits until the whole list has arrived before loading the level.
