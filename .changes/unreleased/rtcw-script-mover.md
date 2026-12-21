---
type: Added
title: Return to Castle Wolfenstein's scripted moves work out their paths
---

A campaign script's `gotomarker` now works out the path its entity takes to the marker (a mover's time from its speed, speeding up or slowing down, turning to face the marker's way), rounds a move that runs beside the script to the server's frame, and settles the entity at the marker when it arrives.
