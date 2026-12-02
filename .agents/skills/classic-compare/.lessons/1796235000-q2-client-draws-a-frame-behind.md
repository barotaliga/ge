---
title: Quake II's client draws a server frame behind the level time; a per-texture mark can lie about one face
date: 2026-12-02
scope: .agents/skills/classic-compare/, games/shooters_edge/labs/gpu_se_original_lab.cpp, genres/brush/read_v38.cpp, genres/brush/app/
concepts: [ripple, water, clock, phase, flowing, texinfo, blend-table, see-through, pixel-match, q2]
---

A picture taken at a Quake II level time shows the client's time about 0.1 s earlier (it has just
been sent that frame and stands at the one before), so anything drawn on the clock (a liquid's
ripple, a light style's letter) is a step behind ours unless the lab draws there too. To find
such a phase, model the surface offline: project the one face from the eye, try each wave step,
and score against the original's pixels; the step that fits names the time. The same model showed
a second fault: a mark kept per texture name (flowing) was true of other faces and false of this
one. A flag the map stores per face stays per face. When a view will not match, draw the suspect
face alone and print its vertices before changing the shader.
