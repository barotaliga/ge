---
type: Added
title: `replay merge --trim` keeps only the part of a match that every demo covers
---

Demos of one match rarely start and end together. With `--trim` each level keeps the stretch all placed demos cover, and a line a demo says what was cut. A game takes part by giving its demo reader a way to cut its own recordings (`ViewReader::cut`); until it does, the command says so.
