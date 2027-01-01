---
title: An effect on a moving thing starts where the thing is drawn, and its flicker has a film's pace
date: 2027-01-01
scope: engine/render/strands.cpp, engine/render/strands.wgsl, engine/movie/trace.cpp
concepts: [strand, trail, rocket, flame, flicker, slow-motion, packet, movie_trace, tail]
---

A rocket's model flew evenly while its flame swung round and its trail jumped: the model was drawn
between two packets, the effects from the newest one, and a direction taken from two such places
points anywhere whenever the place stood still. Hand the effect the drawn place and the thing's own
heading, and `movie::Drawn::tail` to `movie_trace`, which names the difference.

To find which pass draws a wrong thing, skip passes one by one in a film of one second; then print
what that pass was handed, a line a picture. A flicker of 15 Hz looks alive at 144 pictures a second
and is noise at 30: keep it under about 6 Hz, and on the effect's clock, not the frame's, so that
slow motion slows it.
