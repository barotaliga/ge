---
type: Fixed
title: Bodies stay limp after the player respawns
---

In the modern look with `v_ragdoll` on, a dead player's body now stays limp after the player respawns. Before, the corpse the game leaves behind stood back up into its last death frame. That corpse can still be shot apart with `v_ragdoll_gibs`. Players on servers that show the weapon each player carries (`progs/vwplayer.mdl`, common on QuakeWorld servers and in their demos) now fall limp too; before, they always played their death animation. This works in live play and in recorded demos alike.
