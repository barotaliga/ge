---
title: A script that starts every run from one place samples one phase of a command; scan the start finer than a command's travel
date: 2026-12-02
scope: games/shooters_edge/labs
concepts: [lab, scan, phase, aliasing, command, take-off, stair-jump, pairing]
---

The remix physics lab ran each body at a ledge from one fixed start and scanned the point where
it jumped. Every run then met the ledge at the same part of a command (the run-up is the same
commands each time, so the positions lie on one lattice a command's travel apart), and a rule
that fires only where a command ends in a narrow place (ground found within a unit under feet
still rising) fired for one body and never for the other two. It read as a fault of that body
and cost an afternoon of looking for one in its arithmetic. The three bodies agreed as soon as
the start itself moved with the scanned value, in steps finer than a command's travel (half a
unit against 3.2). When a scan's best differs between bodies that should agree, print the
commands round the event for each before believing it: the same event at another phase is a
sampling artefact, not a difference.
