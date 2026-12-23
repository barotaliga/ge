---
type: Fixed
title: gpustats and r_speeds give each part of the frame its own GPU time
---
The GPU's times come back a frame or more late. A part of the frame that came or went in between moved
the times after it to a neighbour's name, now and then with a false 100 ms. They now keep the
names of the frame they were measured in.
