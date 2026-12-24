---
title: A body of solids that never comes to rest has a rule that adds speed; cap the energy, do not damp
date: 2026-12-23
scope: engine/ragdoll/corpse_step.cpp, engine/ragdoll/corpse_solve.cpp
concepts: [ragdoll, corpse, jitter, energy, substeps, rest, ranges, squat]
---

Putting a joint, a range or a touch right by position makes speed out of the correction. In a heap of
limbs two rules undo each other and the heap shakes for seconds. More damping made bodies fall
through treacle; what worked was a rule on the outcome: a piece that is borne ends a small step with
no more energy, speed and height together, than it began with. Take the excess from the parts that
GAINED it. The first version scaled the whole piece, and a shaking foot braked the trunk: in 39 of
1,960 deaths a man stayed sitting, and others sank for 3 s. By part it was none. Limb-against-limb overlap is let out
slowly (0.25 heights/s), never at once.

Taking speed from single parts of a piece in the AIR changes its momentum, and at blast speeds that made
53 times the body's weight times its height in one step: judge such a piece about its own centre and
give its momentum back after (`speeds_after`). Measure the energy every step over all the deaths; the
films did not show where it came from.

Dry friction in a joint as a share of its muscle held arms up in the air (12% of deaths). As a share of
the weight hanging on the joint it stops the creeping and lets every limb down.

A range given back at once throws the body; given back too slowly the body's weight bends a knee
sideways. `kLeanBack` 100 rad/s and a second pass over the ranges of the pieces that bear weight
held both.

A body on its folded legs is stable to a solver, so many deaths ended squatting until the trunk was
tipped sideways while it sits (`topples`). Read contacts BEFORE the step clears them: the first
version read them after and did nothing.

Start test deaths from random animation frames: from the marked pose alone nobody sat, and the films
showed that they did. Compare builds over deaths x seeds in one small program linked to the module's objects (seconds a
round), not over one film.

Count outcomes over random frames, one number each: slid on (path of the pelvis after landing), ends
sitting (chest over pelvis), hangs still above where it ends. A film from one side makes a man lying
along the view look as if he sat: film a suspect from a second side before changing a rule for him.
