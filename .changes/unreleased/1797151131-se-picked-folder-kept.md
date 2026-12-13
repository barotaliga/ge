---
type: Added
title: Shooter's Edge keeps a picked game folder readable in store builds
---

A game folder picked in Shooter's Edge's folder chooser keeps its right in `folders.access` in the player's settings folder, and every launch opens it again before the game looks for its installs, so the Mac App Store, iOS, iPadOS and Android builds still read it in later runs. Desktop builds outside a sandbox write nothing.
