---
type: Fixed
title: The campaign bot shoots buttons from places it can reach and knows the secret doors they open
---

The campaign bot now knows that a button which opens a secret door through a relay has that door as one of its own. Before, the button counted as pressed for good once it was shot, even after the door shut again. The exit of Scourge of Armagon's first map is like this.

When the only spot that sees a shot button can be reached only by riding what the button itself opens, the bot now shoots from another spot it can reach. It no longer picks a spot on a lift's floor either. In hip1m5 it used to stand at a sunken pillar for the rest of the map, waiting for a shot to open its way to the place it shoots from. A lift that hasn't moved through a long wait is now planned around too.
