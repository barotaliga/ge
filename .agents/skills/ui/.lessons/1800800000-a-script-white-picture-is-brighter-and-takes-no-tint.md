---
title: A 2D picture whose script says plain white takes no tint and is lit twice as bright, before the blend
date: 2026-12-03
scope: games/shooters_edge/q3/client/q3_hud_draw.cpp, games/shooters_edge/q3/hud/q3_hud.cpp, games/shooters_edge/q3/labs/se_q3_hud_lab.cpp
concepts: [q3, hud, crosshair, material, white-gain, overbright, tint, blend, picture-lookup, compare-with-the-game]
---

Quake III Arena's HUD names pictures by material. Most have no script or take the 2D layer's
colour, so a tint and a fade reach them. A material whose script sets its colour to plain white
(every crosshair) ignores both, and comes out twice as bright as a tinted picture in the
full-screen game: the gain multiplies the picture's colour BEFORE it is blended, so a half-clear
white pixel lands at full white over a dark floor. Baking the gain into 8-bit pixels clamps too
early and changes nothing; hand it to the box's fill (a colour above 1) and let the raster clamp
after the blend. Look a name up as a material first and as a file second, or the script is never
seen. The se-q3-hud lab drew the crosshair at 151 where the game's own frame had 255 until both
were right; the same frame showed that the flat stand-in for the ammunition's box is the weapon's
icon, not the ammunition's, and that armour's number is amber at any value.
