---
type: Fixed
title: Limp bodies no longer tear the skin between parts two joints apart
---

A body whose bones come from a model's frames now ties together the parts its mesh joins but its tree reaches only through other joints (an arm resting on a trunk, a hand on a hip), keeping that skin within the length the animation shows (`Rig::ties`, `Fit::tie`). The Quake ogre's worst skin stretch over 24 blows drops from 3.41 to 2.67 times.
