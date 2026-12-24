---
type: Added
title: Faces that take light and stop none
---

A scene can mark triangles as open (`bake::Scene::tri_open`): they are lit like any face, and no lamp, bounce or sky is stopped by them. A game gives its doors, lids and lifts to the living light this way, so where one lies flush with the floor the light runs on over the join.
