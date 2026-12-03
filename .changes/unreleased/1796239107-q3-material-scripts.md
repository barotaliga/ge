---
type: Added
title: Quake III Arena's material scripts are read
---

Every `scripts/*.shader` file of a Quake III Arena folder is read into one book of materials, in the order the game itself lists its scripts: each material's stages (pictures, animations, blends, alpha and depth tests, where colour and alpha come from, how texture coordinates are made and moved), its sort class, culling, vertex deforms, sky, fog and surface flags. A definition the game would refuse is refused with its script, line and reason. `ge tool brush -- material <script>...` prints the counts, one material or every material as text; the `q3-shaders` lab counts a whole folder. The materials are not drawn yet: maps of the family still show plain pictures.
