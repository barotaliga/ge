---
title: A field added to MoveState goes on the body's row in the same change
date: 2026-12-20
scope: kits/move
concepts: [wire, pack-body, prediction, lean, state, knobs]
---

Adding to `MoveState` something the step reads (the lean) leaves the wire's replay test green,
because no scenario exercises it, while a predicting client of a game that turns it on would
mispredict on every step. So a new state field joins `wire_fields()` (and a new command input the
command's bytes) in the same change, with a round-trip test of its own; the `move-predict` digest
holds, because the field's value is 0 in its scenarios. A feature that edits the command before
the rest of the step reads it (the lean drops the strafe) copies the command once at the top of
`step_move` and hands the copy on, so the signature stays `const MoveCmd&`.
