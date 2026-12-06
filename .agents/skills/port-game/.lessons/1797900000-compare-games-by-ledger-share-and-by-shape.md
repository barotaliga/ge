---
title: Two numbers answer how far a game is: its ledger's done share and its standing in the shape table
date: 2026-12-06
scope: docs/porting-games.md
concepts: [ledger, done-share, module-shape, parity, audit]
---

"Is game A as complete as game B" has two answers, and they differ. `node porting/ledger-count.mjs`
gives each ledger's done, missing and not-taken rows. done ÷ (done + missing) is the share, and
not-taken rows stay out of it. On 2026-12-06 Quake and Quake II were at 100% while Quake III Arena
was at 83%. Yet Quake was the least modular of the three, and Quake III Arena led in five areas.
So answer with both numbers: the ledger's share, and each game's row in `docs/porting-games.md`
§ One shape for every game. Also check what each ledger is measured against. A ledger read
against the original release only is not comparable to one read against a modern client.
