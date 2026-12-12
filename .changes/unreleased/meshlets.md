---
type: Added
title: Meshes cut into meshlets for mesh shaders and cluster culling
---

`render::build_meshlets` cuts a triangle list into compact clusters of at most 64 vertices and 124 triangles. Each cluster has a bounding sphere and a normal cone, and `meshlet_backfacing` skips a whole cluster when it faces away from the eye.
