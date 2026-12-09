---
type: Changed
title: Limp bodies land without wobble and swing with a real limb's weight
---

`engine/ragdoll` bodies no longer behave like jelly: each step runs as 8 small steps, every bone is put back in its exact shape on every pass, a bone's mass is placed so it swings as a solid limb, and the body's tissue soaks up a landing while it touches the world. A dead body goes quiet in about half a second instead of ringing for over a second, its bones no longer stretch or squash, and it stops sliding by dry friction. `Settings::iterations` is replaced by `substeps` and `passes`, with new `grip` and `tissue_per_s`; the body sleeps by its kinetic energy.
