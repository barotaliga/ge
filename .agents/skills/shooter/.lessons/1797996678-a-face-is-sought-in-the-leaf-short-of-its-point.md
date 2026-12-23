---
title: Seek a struck face from in front of its point, never with a point past the wall
date: 2026-12-23
scope: games/shooters_edge/client/face_hit.cpp
concepts: [face-hit, leaf, lightning, land-bolt, silent-miss]
---

`face_hit` reads the faces of the leaf two units short of the point it is given. A caller that adds
a margin past the wall hands it the solid leaf, which has no faces: it answers "no wall" every time
and nothing fails, only the effect is missing (every bolt of lightning, a day of films). Pass the
point told, let the search's own reach cover the margin, and try once more from a hand back. A
fixture-hall test of the caller finds this at once; a film of a new effect does not, because nobody
knows yet what should be there.
