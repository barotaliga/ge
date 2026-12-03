---
type: Added
title: Quake III Arena maps in the modern look keep their flames, fog, mirrors and sky
---

A Quake III Arena map drawn in the modern look (`r_quality` 1 to 10) now shows what one picture a surface could not: its flames, beams of light, teleporter glows, marks laid over walls and the glows that pulse on lamps and pads are played stage by stage over the frame as light, a glow that lies under a grate or behind a teleporter's turning rings is drawn with them, its fog volumes lie over the frame as in the classic picture, its mirrors and portal screens show their views, and its own sky (the far box and the cloud layers) is drawn with the sun where the map has it. Over 70 views of the 36 stock maps the modern look's mean level is 1.05 times the classic picture's at the median and within a fifth of it in every view. The `q3-look` lab's `--modern=1` draws them (`--over=0`, `--own-sky=0` and `--through=0` turn each part off). Two mirrors that lie in one plane in two rooms each show their own room in the classic picture too. The game itself does not draw these maps yet.
