---
title: A header's "Not yet" outlives the row it waited for: check both when closing
date: 2026-12-25
scope: games/shooters_edge, porting/shooters-edge
concepts: [ledger, closing, stale-header, not-yet, partial]
---

Closing Return to Castle Wolfenstein's campaign, 7 file headers still listed things as missing that
other rows had built since, and the ledger's partial rows quoted them. `grep -rn "Not yet" <module>`
first and settle each line against main: built (drop it), real (build it), or the original never does
it either (say so as a fact). The same goes for a roadmap row's "Left" and "Next": each pointed at
rows done days before, so the row could simply close.
