---
type: Added
title: Classic remix's cr_physics carries a game's collision, and reaches Quake III Arena
---

`cr_physics` now brings the named game's collision with the rest of its physics: how a blocked slide turns, where a step is climbed, how far under the feet the ground is looked for and how close to a wall the body stops. It takes `q3` beside `q1` and `q2`, in every classic game and each way, and a body needs none of the named game's content to wear its physics.

New server settings: `pm_collision` on the classic rules (1 Quake's own, 2 Quake II's, 3 Quake III Arena's, told to clients so they predict it), and `sv_physics` on a Quake III Arena server (`q1`, `q2`). A Quake II server's `sv_physics` takes `q3` beside `q1`. Each is read at the map's start.

Under `cr_physics q1` Quake II and Quake III Arena now take Quake's second jump at a ledge's lip (ground found under feet still rising slowly, the jump added to the rise), and under `cr_physics q3` Quake and Quake II lose the stair jump but climb a ledge within a step of the ground.
