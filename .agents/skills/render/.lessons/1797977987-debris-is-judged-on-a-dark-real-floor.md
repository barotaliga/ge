---
title: Judge debris, dents and dust on a dark real map from standing height, not on the lab's pale wall
date: 2026-12-22
scope: engine/render/strikes_flying.wgsl, engine/render/strikes.wgsl, engine/lab/labs/gpu_strikes_lab.cpp
concepts: [weapon-effects, held-fire, molten, gas-globe, chips, debris, dent, dust, dark-floor, exposure]
---

Three things looked right on a pale lab wall and wrong on a dark plate floor: four-faced flakes read
as black paper scraps (a piece needs eight faces, a fresh side paler than the ground, and most
pieces tiny), a steel dent's white gleam read as a coin (its gleam goes with the wall's own
brightness), and dust in the wall's colour veiled the floor (dust is whiter than any face of what it
came from, thick for a tenth of a second and gone by a quarter). The lab's `room` sheet stands the
eye 2.2 m off dark stone and plate; look at it first.

On the game's own dark floor two more showed: broken stone multiplied from a grimy texture stays
grimy and the crater vanishes, so its inside is a pale colour of its own LAID OVER the picture
(`strike_pale`); and marks that multiply or add compound where a stream of rounds lands on one spot
(a nailgun built a white ring), so every mark must settle on one colour however many lie there.

A hole in a floor under an even ceiling has no lit side and reads as a stain, however deep it is:
`fs_mark` gives a blast's hole a low light of its own where the room has none, and fills it with
slabs tilted each their own way. Cut cells with an even gap read as cobbles; bend them and let some
lie tight. The same goes for polished metal (`casings.wgsl`): an even room reads as clay, hard steps
in what it mirrors read as brass.

A gun held on one spot is the other thing one hit never shows (the lab's `poured` sheet): molten
pools whose heat added up went flat white, so a hot pool hides what is under it. A round's own light
must be out before its heat shows, or plasma goes blue, pink, orange. Fire inside a clear shell
(`gas_globe.wgsl`) needs clear gas between it and the skin and small folds; one low-frequency noise
across the whole ball reads as a biscuit.
