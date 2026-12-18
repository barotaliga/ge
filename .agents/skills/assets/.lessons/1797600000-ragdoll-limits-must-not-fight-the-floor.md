---
title: Joint limits that move whole bones fight the floor's contacts; limit one side or one turn
date: 2026-12-18
scope: engine/ragdoll/body.cpp
concepts: [ragdoll, joint-limits, swing, twist, hinge, fold, contacts, shape-matching, derive]
---

Swing cones and twist ranges at every joint, solved by turning a bone's piece apart, tore the
derived skin 2-4 times and bounced bodies off the ground in every variant tried (order, partial
strength, skipping points in contact, pulling ends apart): a limit pushed points into the floor,
the contacts pushed back, and each pass undid the other. What holds: a one-sided half-plane on a
hinge's far end (move the child's end AND its fins by the share along the child, or shape matching
dilutes it), and a head twist read from the bones' turns after matching, put right by setting the
child's turn and re-placing its four points from its shape (a partial re-match overshot to 97
degrees). The old hinge rule (distance to the parent's front fin) only stops folding PAST the death
pose either way: it never makes a joint one-way. Measure a fold against the parent's own fin, not a
fixed world direction, or a spinning body reads as a bend.

A one-way limit read from sampled frames can disagree with the death pose (frames not read, a pose
between frames): check each limit against the pose at `make_body` and drop the ones the pose
already breaks, or the first pass flings the limb (Quake II gunner 1.5 -> 3.1x). Test a rig change
on the games' real models, not only the made-up figure: ask the GPL side for a plain number dump
(frames, triangles, death pose, frame) and run derive/fit/make_body on it in a scratch harness.
