---
type: Changed
title: Maps load faster, and take less graphics memory
---

A map's textures, its models' enhanced skins and its rebaked light are read side by side, and the
original 3D-card look's own copy of every texture is made only when that look is on, about 50 MB
less graphics memory in every other look. Turning that look on during a match loads the map again.
