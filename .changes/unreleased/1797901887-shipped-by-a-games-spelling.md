---
type: Fixed
title: "A game's own defaults are no longer saved as the player's"
---

Values a game's own files set under that game's names for settings were written to the player's config, where they stayed after the choice that brought them was undone. They are now that game's defaults, as they already were under our names; what the player sets still wins and is saved. Expressions (`if`, `eval`) also read a setting by a game's name for it, and the console's messages about a missing key or value read as plain usage lines.
