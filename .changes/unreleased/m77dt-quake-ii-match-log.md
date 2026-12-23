---
type: Added
title: Quake II servers can write a match log
---

`sv_matchlog matches.log` has a Quake II server write each match to a file that programs for statistics can read: who came and left, every kill, items taken, what was said and the final scores. `sv_matchlog_sync 1` puts each line on the disk at once. Off until a server names a file.
