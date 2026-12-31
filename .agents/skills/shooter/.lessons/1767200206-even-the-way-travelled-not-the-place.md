---
title: Uneven demo movement is evened along the way travelled, never by averaging places
date: 2026-12-31
scope: games/shooters_edge/client/demos
concepts: [demo, demo-lerp, demo-pace, qwd, judder, interpolation]
---

A client's recording holds two or none of a player's commands in a frame, so a curve through the places
keeps the stop and the double step, and working out each player's own clock from the frames gained
nearly nothing (4.70 to 4.23 units a picture). Averaging HOW FAR along his way he is did (0.57), and
leaves corners alone, where averaging places cuts them. It needs the frames that come: a second reader
kept from picture to picture, checked by "the frames held ahead are what a copy of the reader reads".
