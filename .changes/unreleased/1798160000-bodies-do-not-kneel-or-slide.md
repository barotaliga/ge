---
type: Fixed
title: Dead bodies no longer kneel, end up sitting, or slide on over the floor
---

A body in `ge::ragdoll` that comes to rest on its folded legs is tipped over them at once instead of kneeling for a second or sitting for good, and one that lands on its limbs grips the floor. One that lies over an edge or on stairs no longer turns there for seconds. `Corpse::squat_side` is now the vector `squat_way`.
