---
title: A sweep that runs along a slope starts half a unit clear of it, and a test notch is measured for the body's middle
date: 2026-12-23
scope: kits/shooterbots/way_look.cpp
concepts: [way-finding, sweep, slope, notch, ladder, leaning]
---

A spot a sweep came to rest on is 1/32 off the face, so a sweep parallel to that face stops at once at
some places and not at others (`WayLook::strip` failed for one notch in six). Lift the start by 0.5.
When a fault says "a strip 6 wide", that is the play of his middle: between the sides' feet there is his
width more. A steep side with rungs is a ladder, not a slope: taken as a slope he "slides" to a place
where the rungs in fact hold him, and never gets off it.
