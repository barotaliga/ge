---
type: Changed
title: Traced shadows at half resolution, bounce in the walls' colours, Quake III lamp faces
---

With `r_raytrace` on, the moving lights' traced shadows are worked out in their own half-size pass and smoothed over frames (`r_raytrace_half`, on by default; 0 traces every pixel). The bounce from moving lights (`r_raytrace 3`) now gives back each wall's own texture colour, and Quake III's lamp faces (shaders with a surface light) count as real light sources like Quake's.
