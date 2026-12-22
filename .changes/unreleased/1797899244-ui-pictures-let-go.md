---
type: Fixed
title: "Menu pictures no longer pile up on the GPU"
---

Every picture a menu or a HUD had ever drawn stayed on the GPU until the game closed, so browsing many maps' pictures or switching games kept using more memory. A picture nothing has drawn for a few minutes is now let go, and uploaded again if it is drawn later. A replay saved over an older one on a full disk now leaves the older one whole.
