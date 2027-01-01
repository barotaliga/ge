---
title: A painted face is bent by sliding its paint, and its own frame decides left
date: 2027-01-01
scope: engine/face, engine/lab/labs/face_lab.cpp
concepts: face, expression, marks, mirrored, left, winding
---
Moving a model's few corners cannot smile: the face is cut fine, and each small corner lands somewhere else
on the surface at rest, so the outline stays and the paint moves. Two things went wrong on the way:
a loaded model's left is -x, so marks read off a picture need the stance's left, and a mirrored head with its
triangles not turned round shows its inside. Look at `labs face` first: both are plain at a glance. A
pipe or a hood that hides a mark from in front takes the mark; move the mark onto the skin.
