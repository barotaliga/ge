---
title: Test a seek back that lands exactly on a snapshot, under ASan
date: 2026-12-30
scope: games/shooters_edge/client/demos/timedemo.cpp, games/shooters_edge/games/q3/client/q3_demo_play.cpp
concepts: [demo-seek, snapshot, use-after-free, module-view, jumps]
---

A seek back copies a snapshot and reads frames up to the time asked. When the time asked IS the
snapshot's, no frame is read, so whatever the copied state still points at in the old reader stays. Quake
III's view pointed at the old reader's stream, freed by the copy: tests that seek to a time between two
snapshots never saw it, a window seeking to a round 30 s did at once.
