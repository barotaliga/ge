---
type: Fixed
title: Traced ambient occlusion no longer crashes the software GPU adapter
---

The ray tracer's body loops are skipped when no ray in a group is still running, so the traced ambient occlusion (`r_raytrace 1`) runs on the software adapter (lavapipe) without the null read that crashed it on a full map.
