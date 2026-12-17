---
type: Added
title: Quake III Arena maps travel as map packs
---

A Quake III Arena map's pack (`maps/<name>.pk3`) now carries its materials: `secli map pack` follows each surface's material to its script and the pictures it draws, and writes the pack as a `.pk3`. While the map is played, the pack's scripts and pictures are read with it. A server playing a map out of its pack offers it to every client as one download, which players of the original game mount as a pack of their own, while our client keeps it beside the map.
