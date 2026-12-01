---
type: Changed
title: Quake II's collision walks its map faster
---

A box swept through a Quake II map reads each node with its plane in one record and walks straight down while the box stays on one side, so the sweep costs about a tenth less. Every collision lands on the same bits.
