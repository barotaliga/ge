---
title: Exact part membership alone tears worse than a guessed bind; the blend and twist limits matter more
date: 2026-12-10
scope: engine/ragdoll/derive.cpp
concepts: [ragdoll, derive, rig, skin, stretch, twist, smoothing, sample-models]
---

Bones derived from a model's frames put every vertex on the right part, yet bound one bone a
vertex with no blend the skin's worst edge stretched 5-6 times on the `ragdoll-derived` figure
(the generic biped's smoothed bind: 1.7-1.9). The body lets a limb twist about its length and bend
past the animation, and a band of skin across a joint that follows one side shears. Blending along
the skin at 0.22 of the height brought the derived rig to 1.5-1.6. Two traps on the way: a stretch
measured against the death pose counts what the animation itself does (the made-up figure's own
walk stretches a knee band 4.6 times), so compare against the generic fit on the same mesh, not
against 1; and a made-up figure shaped like the generic biped flatters the generic fit: give it a
gun and a hand on the hip before trusting the comparison.
