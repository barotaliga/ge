---
title: Measure every thing a played demo draws, per format; one walker's eye in one format hid a view that was not smoothed at all
date: 2026-12-04
scope: games/shooters_edge/client, games/shooters_edge/labs
concepts: [demo, lerp, smooth, curve, look-ahead, se-demo-smooth, judder, format, view, eye]
---

Demos were "drawn between frames" for weeks and still looked jagged. Three causes, none found by
reading: a format whose module keeps its own scene had no player entry under the view, so the
shared code left its eye at the newest frame (100% of pictures repeated); a recording whose clock
starts hours on stood still at the start; and a straight line between frames changes speed at every
frame. All three showed in minutes once the `se-demo-smooth` lab ran on one real file of each
format at 120 pictures a second and counted the other players, the things and the view's turn
beside the eye.

Two more things worth keeping. The mean change of step from picture to picture cannot tell a curve
from a line (a curve spreads the change over the pictures, so its mean is no lower): judge a curve
by the largest change. And a curve that only looks back is barely better than the line (the worst
tick fell by a third in a model); reading one frame ahead from a copy of the reader made it five
times smaller, and costs no delay, since the reader itself stays where it was.
