---
type: Added
title: Players' own recordings and Quake II multiview recordings reach the demo master
---

A server with a demo master set (`sv_demo_master`) now also sends the recordings the classic games write themselves: every player's own QuakeWorld recording (`sv_demo_pov 1`) and Quake II's multiview recording (`mvdrecord`). Each is packed as a `.ged` beside the original when it closes; a file that cannot be packed is skipped with one console line naming it and why.
