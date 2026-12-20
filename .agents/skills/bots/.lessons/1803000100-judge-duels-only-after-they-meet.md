---
title: Judge a duel feature only once the duellists meet
date: 2026-12-20
scope: bot/brain, games/shooters_edge/labs/se_team_lab.cpp
concepts: [duel, ab-test, stalemate, se-team, judging]
---
A `se-team --size=1` duel can run ten minutes at 0 to 0 with no shot fired (dm6 seeds 3 and 4):
each holder sits on its own items. Those seeds say nothing about any feature, and a head to head
over six seeds is then four seeds. Check the per-seed table for 0.00 rows before reading a mean,
and run duel A/Bs with `--features=+duelhunt` on both sides so the duellists meet. Duels swing
about 30 frags a seed, so they need more seeds than a 4on4 for the same certainty.
