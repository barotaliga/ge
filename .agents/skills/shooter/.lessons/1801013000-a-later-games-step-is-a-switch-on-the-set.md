---
title: A later game's variant of a set's rule is a switch on that set, not a new set
date: 2026-12-20
scope: genres/shooter/collide_q3.cpp
concepts: [collision-set, step-slide, switch, full-step, golden, test-world]
---

A game whose collision is one set's with one rule changed (its step rises a whole step or not at
all) gets a `kCollide*` switch that set reads, off by default, so the set's own game keeps its
golden and the new game hands the switch in through `CollideBody::options`. A whole new set would
copy the slide for one branch. To prove such a switch, a tiny world of upright boxes swept by the
slab test in the test file is enough: start the box a sixteenth over the floor, since a sweep that
starts exactly on a face enters it at a fraction of zero and the slab test does not count it.
