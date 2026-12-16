---
title: The own body is seen only through a player's lens and from in front of the chest; a camera inside a box sees nothing of it
date: 2026-12-16
scope: engine/camera/own_body.hpp, engine/lab/labs/gpu_morph_lab.cpp
concepts: [own-body, v_body, first-person, neck, level-cut, fov, back-face-culling]
---

Looking down from the eyes on the neck, the body sits at the bottom of the view: a lab's narrow
lens (0.7 rad vertical) at 60 degrees down misses it entirely and shows only ground. Picture it
through a player's lens (`fov_y_of(90 degrees)`) at about 70 degrees down, the figure mid-stride
so a leg reaches out past the chest. Morph draws cull back faces, so an eye inside a box head
sees nothing of the head: the level cut matters for real models whose face and jaw stand in front
of the eyes, not for the box runner. The eyes' forward reach levels off near 65 degrees down (the
nod swings them under the brow) and drops a millimetre by 75: test forward-ness only up to 60.
