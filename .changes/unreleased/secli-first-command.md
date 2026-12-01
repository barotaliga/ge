---
type: Fixed
title: secli works on a machine where the game never ran
---

On a machine where Shooter's Edge had never started, every `secli` command (even `where`) refused because the game's own folder did not exist yet. The first command now makes that folder as the game's first start would; an install the player names that is not there is still refused.
