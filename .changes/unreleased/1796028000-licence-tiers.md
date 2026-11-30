---
type: Added
title: The build says which licence each game goes out under
---

The tree now has three licence tiers: MPL-2.0, GPL-2.0-or-later and GPL-3.0-or-later. A configure prints each game's licence and writes it as `BUILD-LICENCE.txt`, which the package installs beside the licence texts, the GPL version 3 text among them. A game's licence is the highest tier among its own code and the game modules it builds, which Shooter's Edge picks with `SE_GAMES`. The repository's check holds that no file includes one of a higher tier and that no game module includes another.
