---
type: Fixed
title: The software look draws texels in the originals' 8-pixel spans and picks a sloped face's mip as they do
---

With `vid_ref soft`, a wall's texels are now found exactly every 8 pixels along a row and stepped in a straight line between, counted from where the face comes into view on that row, as Quake's and Quake II's software renderers drew them. A sloped face takes the same mip level as in the originals (it was drawn one level too sharp). The eye stands a 32nd of a unit off the map's grid in Quake and a 16th in Quake II, as in the originals, which puts every texel's edge on the same pixel as theirs. Quake II's doors, buttons and lifts travel 2 units further, the distance the original moves them.
