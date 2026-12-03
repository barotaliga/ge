---
type: Added
title: Quake III Arena's maps in the modern look
---

A Quake III Arena map now goes through the same renderer as Quake's and Quake II's at quality 1 to 10. `brush/material_face.hpp` reads each material as one picture a surface: the stage that paints it, later still pictures laid over it or multiplied in made part of the one, whether it is solid, cut, a window or hidden, what lights it and where it glows. The scene (`app/draw_data.hpp`) keeps the map's lightmap pages in its light atlas and gives every triangle lit by its vertices a small block of luxels, the stored light shifted up as at quality 0, so a room is as bright in both looks. The `q3-look` lab's `--modern=1` draws each view both ways, side by side. Not there yet: stages that move, flames and other surfaces that only add light, fog volumes, and views through portals.
