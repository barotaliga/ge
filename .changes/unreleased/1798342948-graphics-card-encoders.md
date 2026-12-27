---
type: Added
title: Films are made by the graphics card on Windows and Linux too
---

`--codec=auto` and `--codec=h264` now record through Media Foundation on Windows and VA-API on Linux, as they do through VideoToolbox on a Mac, and fall back to AV1 when the machine has no working encoder.
