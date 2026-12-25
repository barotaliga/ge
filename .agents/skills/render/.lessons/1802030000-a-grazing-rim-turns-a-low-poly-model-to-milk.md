---
title: A rim by the angle to the eye turns a low-poly model to milk; draw the turn of the normal
date: 2026-12-24
scope: engine/render/viewmodel.wgsl
concepts: [cloak, glass, fresnel, rim, outline, low-poly, held-weapon, tuning]
---

A glass weapon with the usual Fresnel rim looked right on the lab's rounded model and flat, milky and
yellow on the games' own: half of a low-poly gun held at the eye is faces seen along themselves. What
reads as an edge on both is how fast the face's normal turns from one pixel to the next
(`fwidth` of it), with the broad rim kept under a tenth. Judge such a look on a low-poly gun and a
detailed one, in a light map and a dark one, side by side with the solid gun, before settling a number.

Judge it on a polished metal too: all of a metal's light is the room it mirrors, so "keep the bright
parts" by the finished colour kept a brass scope solid. Tell the lamps' highlights from the mirrored
room before they are added up (`held_spark`).

And before a wall DIMMER than the gun, on a NARROW ROUND part (a scope on q3dm6). Two faults looked the
same there, a plain brown tube. A fixed share of the gun's light outshines a wall at 2% of white, so cap
it by what is seen through it. And a bend toward the part's middle is a magnifier: it stretches one patch
of wall over the whole tube. Bend outward. The second was found only by drawing each term of the glass by
itself (the world behind, the gun's light, the lines) in one run: do that before tuning a number twice.
