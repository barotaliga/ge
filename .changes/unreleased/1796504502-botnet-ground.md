---
type: Changed
title: The bots' net sees the ground round the player
---

The trained bots' view (version 5, 106 inputs) adds the head room, the floor's slope, the liquid at the feet and a 5 x 5 grid of the floor's height and liquids round the player, none of it a map coordinate, so a net can carry to maps it was never trained on. Nets of view 4 are refused; train again with `secli bots train --fresh`. The `se-botnet` lab now says where a bot's standing time went.
