---
type: Changed
title: The connection settings are shared by every game on kits/gen3
---

`add_gen3_join_cvars` registers `cl_maxpackets`, `cl_timenudge`, `cl_packetdup`, `snaps`,
`handicap` and the rest the shared join reads; a game hands in its own default for `snaps`.
