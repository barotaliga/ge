---
title: A staged material for a one-picture renderer: read the stages once on the CPU, and lay what is still into the picture
date: 2026-12-03
scope: genres/brush/material_face.cpp
concepts: [material-face, modern-look, one-picture, stages, layers, cutout, window, vertex-light, luxel-block, light-atlas, q3-look]
---

Bringing the 46 family's maps into the renderer that draws one picture a surface took no shader
change, because every question was answered on the CPU before the scene was built:

1. **Find the stage that PAINTS, not the first stage.** The first stage is often the lightmap, a
   reflection, or a fire that scrolls behind the wall's own picture. The base is the first stage
   with a picture file laid by the surface's own coordinates that is not added; when the base
   moves and a later still picture is blended over it, the still one sizes the face.
2. **Lay the still layers into the picture.** A wall drawn over a fire through its alpha, dirt
   multiplied in, a sky's two cloud layers: composing them once (`FaceLayer`, `face_picture`)
   gave the right look where "first picture wins" drew a whole wall as fire.
3. **A stage that only multiplies with nothing under it is a tint, not a surface.** A fog
   volume's drifting cloud read as a base drew a white floor. Hidden, like one that only adds.
4. **Vertex light fits a lightmap renderer as luxels.** A triangle lit by its vertices gets a
   4 × 4 block in the light atlas, its corners' colours at three cells' middles and the plane
   through them carried to the rim: one bilinear read then gives the same blend the vertices
   would. No second light path in the shader.
5. **Hold the two looks to each other by a number.** The lab draws classic and modern from one
   eye and prints both mean levels; indoor views landed within about 5% on the first run because
   the stored light takes the same shift in both. A wrong reading shows as a number first.
6. **Before the real build was free, the new objects were linked into a private copy of the
   labs** (the tree's compile commands with the paths swapped, the new objects first on the link
   line). Every object that sees a changed record must be rebuilt with it, or the old layout
   crashes in a constructor.
7. **List what is worn with no picture, by name and face count.** The lab's table of textures
   some face wears with no pixels found three faults a mean level never would: a sky whose far
   box is not in the files (its cloud layers are its colours), a clip texture whose script has
   no stage (the map's own never-drawn mark hides it), and a fog's cloud.
8. **One view far off the line is a different fault from many a little off.** One frame at
   three times the classic level was not light at all: a body in the engine's night sky seen
   through a sky face. Look at the picture before tuning a gain.
