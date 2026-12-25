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
