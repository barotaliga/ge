---
type: Added
title: The meshlet pass, on the side device or on Dawn
---

`render/meshlet_draw` draws a mesh cut into meshlets either way and gets the same picture. On a GPU with mesh shaders, the native side device draws one workgroup per visible meshlet and drops back-facing triangles in the shader. Everywhere else, Dawn draws runs of visible meshlets as indexed draws. Both keep the same meshlets: a bounding sphere inside the view and a normal cone that does not face away.
