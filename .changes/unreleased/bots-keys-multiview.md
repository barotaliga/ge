---
type: Added
title: secli bots keys trains a keys model, and bots train --keys reads every player of a multiview recording
---

`secli bots keys <folder>` pairs each multiview recording (`.mvd`) with the client recordings of the
same game beside it (`<name>.qwd`, `<name>-<n>.qwd`), finds each client recording's player among
the multiview's, labels his stretches with the commands that ran in them, and trains a small keys
model on them with whole games held out (the simulation's search and the model scored side by side
on those games). `secli bots train --keys=<model>` then reads multiview recordings too: every
player's keys are guessed by the model and become training rows, a guess kept only when the model
is at least `--keys-least` sure (default 0.5). The `se-mvkeys` lab scores both guessers on one
game recorded both ways.
