---
type: Added
title: Servers teach their bots from the matches they record
---

A QuakeWorld server with `sv_botnets 1` teaches its bots from the matches it records: after each match the bots' where head (which key areas players hold and when) is trained a little further on the server's last recordings and kept only when it predicts the newest match better. The bots run beside that server play with it. `secli bots refine` does the same over recordings, folders of them or their web addresses.
