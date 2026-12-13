---
type: Fixed
title: Quake III's lava, water and slime get classic enhance's liquids
---

Quake III Arena maps keep their liquids in brushes, not in the map's cells, so the enhanced lava, water and slime were never made there and their switches changed nothing. A point's liquid is now read off the brushes that hold it, so Quake III's pools get the enhanced surfaces like Quake's and Quake II's, and `ge map liquids` and `ge map slice` find them.
