---
type: Fixed
title: Limp bodies' skins stretch over joined parts; the view under water no brighter than over it
---

`ragdoll::bind_skin` takes the mesh's triangles and smooths each vertex's bones with the skin round it (along the skin, up to four bones a vertex), so a model whose mesh joins parts the body keeps apart (a gun hand on the hip) no longer tears into long sheets as a limb swings. The view under water lifts the picture only by the light the water over the eye has taken, so a pool in a dim room is no longer two to three times brighter than the room.
