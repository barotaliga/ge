---
type: Changed
title: Quake III maps load faster in the modern look
---

A Quake III Arena map whose own sky is drawn no longer builds the far land round it at load: that
land never shows under the map's own sky, and it is now built on the first frame that draws it. On
the demo `four` at quality 1 the map's read takes about half as long.
