---
type: Added
title: Depth for the side pass, carried into Dawn's frame
---

A mesh pass on the native side device can now test depth and write the depth it keeps to a shared R32F image (`SideMeshInputs::depth`, `SideImageUse::depth`). The meshlet pass draws with depth on both paths. `render/side_depth` writes the shared depth into the depth target of Dawn's frame without changing any value, so Dawn's later passes test against what the side device drew.
