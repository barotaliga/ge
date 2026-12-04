---
type: Fixed
title: Quake III Arena keeps its picture when the quality is changed inside a map
---

Changing `r_quality` to or from 0 while a recording played or in a match joined left the map
drawn by the wrong renderer: square quarter-size pixels and a bare sky at quality 0, or the
classic picture at quality 10. The map is now made again for the look asked for, and keeps the
look it has until then. A map's own sky is drawn the same at every quality: at quality 1, 2 and
5 its bare picture showed under its cloud layers (q3dm6's sky came out yellow).
