---
type: Added
title: Ragdoll bones derived from a model's own animation
---

`ge::ragdoll::derive_rig` splits a vertex-animated model (every frame stores every vertex, no skeleton) into the parts that move rigidly together across its frames, finds the joints between them and builds a tree of bones the limp body takes, with each joint's range from what the animations reach. `fit_rig` lays the rig over the pose a creature died in and `bind_rig` binds the skin by part, blended along the skin at the joints. A model whose frames move it as one piece gives no rig and keeps a generic shape. New lab: `ragdoll-derived`.
