---
title: A thin door may fill no bot-map area marked as a mover, so its route stays open
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain_doors.cpp
concepts: [q3-brain, open-door, mover-areas, trigger-multiple, se-q3-brain]
---

- A Quake III bot shuts a door's areas to routing while it goes for the door's opener, but only
  areas the bot map marks as a mover. A thin door (q3dm7's lowering door, 12 units deep) sits in
  cluster-portal areas with no mover mark, so nothing is shut and the walk to a trigger on the
  far side still leads through the closed door. The bot then gives up after the walk's time and
  tries again two seconds later: a quarter of one bot's match on q3dm7 is spent this way, as the
  game's own bots spend it.
- A button's goal box is offset by a unit on the side it is pressed from, so a bot pressing it may
  never count as touching; count the button's moving (its entity's origin changed) as pressed too.
- Watch a door with `se-q3-brain --pack=... --map=q3dm7`: the table's `open door` column is the
  share of frames a bot spent going for an opener.
