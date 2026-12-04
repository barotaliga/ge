---
type: Changed
title: Played demos move on a curve through their frames
---

A played demo's players, things and view now run on a curve through the recorded frames, so a turn or a run keeps its speed across them instead of ticking at each one; most visible in recordings of ten or twenty frames a second. `demo_lerp 1` keeps the straight line between frames and `demo_lerp 0` draws each frame as read. A Quake III Arena recording's own view is drawn between its snapshots, where it stepped before, and a Quake recording from a server that had been up for hours starts at once instead of standing still.
