---
type: Fixed
title: Limp bodies lie on their skin, not in it
---

A body whose bones come from a model's frames now carries skin balls where its skin bulges past the balls at its joints (`add_probes`, called by `fit_rig`), so a wide chest or a fist round a gun no longer lies through the floor: the Quake soldier's deepest skin under the floor at rest drops from 7.5 cm to under 1.5 cm, the Quake II gunner's from 5.5 cm to under 1 cm. A body holds up to 96 points (`kMaxPoints`, was 64).
