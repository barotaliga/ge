---
type: Added
title: secli bots train keeps the bots' net learning from new recordings
---

`secli bots train <folders> --store=<dir>` reads the recordings the store has not seen into training rows, trains the bots' net again on them and a share of the older ones (`--old`, drawn afresh each day), and writes the net a server names with `sv_botnet`. `--maps` and `--modes` choose what is read, and every net trained is kept with a line saying what it learnt from, so a daily job can run it.
