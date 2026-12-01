---
type: Fixed
title: Morph models fit a smaller GPU's storage binding
---

Every vertex of a morph model's frames now takes 16 bytes instead of 32: the position as is and the normal folded onto an octahedron in two 16-bit numbers. A whole level's models (a mission pack's largest maps reached 178 MB) now fit the 128 MiB a storage binding can hold on many GPUs. Where they still do not, `create_morph` says so on the error channel and returns false, so only the models go undrawn and the world still draws. `GE_GPU_STORAGE_MIB=<n>` holds that binding to n MiB, to try a smaller GPU's cap on any machine.
